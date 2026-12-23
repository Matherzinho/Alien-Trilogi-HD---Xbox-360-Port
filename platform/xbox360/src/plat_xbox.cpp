#include <algorithm>
// Xbox 360 platform layer: clock, log, pad (XAM), sound (xsdk_audio), and the entry point.
// Test hooks, files next to the .xex:
//   input.txt    lines "first last buttons [lx ly rx ry]" in presented frames (buttons: hex SDL bits, 30 LT, 31 RT),
//                added to whatever the real controller is doing.
//   capture.txt  frame numbers to save as shot-N.ppm
//   exit.txt     frame number after which the game quits
//   audiodump.txt  seconds of the mix to save as audio.raw (48 kHz stereo, 16-bit little endian)
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <array>
#include <mutex>
#include <malloc.h>
#include <new>
#include <ctime>
#include <string>
#include <vector>
#include "xsdk_first.h"
#include "plat.h"
#include "xbox_video.h"

void plat_log_memory(const char* when);
namespace {
struct Step { unsigned from, to, buttons; int lx, ly, rx, ry; };
std::vector<Step> gScript;
unsigned gExit = 0;
unsigned gRumbleUntil = 0;

void (*gFill)(void*, short*, unsigned) = nullptr;
void* gContext = nullptr;
volatile bool gStop = false;
xsdk_HANDLE gFeeder = 0;

uint32_t feeder(void*) {
    static short pcm[XSDK_AUDIO_FRAME_SAMPLES * 2];
    FILE* dump = nullptr;
    unsigned dumpLeft = 0;
    if (auto f = std::fopen("game:\\audiodump.txt", "r")) {
        unsigned seconds = 0;
        if (std::fscanf(f, "%u", &seconds) == 1 && seconds) { dumpLeft = seconds * 48000; dump = std::fopen("game:\\audio.raw", "wb"); }
        std::fclose(f);
    }
    while (!gStop) {
        float* frame = nullptr;
        const NTSTATUS status = xsdk_audio_next_frame(200, &frame);
        if (status == STATUS_INVALID_HANDLE) break;
        if (!NT_SUCCESS(status) || !frame) continue;
        gFill(gContext, pcm, XSDK_AUDIO_FRAME_SAMPLES);
        if (dump) {
            unsigned short little[XSDK_AUDIO_FRAME_SAMPLES * 2];
            for (int i = 0; i < XSDK_AUDIO_FRAME_SAMPLES * 2; ++i) little[i] = __builtin_bswap16(static_cast<unsigned short>(pcm[i]));
            std::fwrite(little, 1, sizeof little, dump);
            if (dumpLeft > XSDK_AUDIO_FRAME_SAMPLES) dumpLeft -= XSDK_AUDIO_FRAME_SAMPLES;
            else { std::fclose(dump); dump = nullptr; plat_log("audio: dump done"); }
        }
        std::memset(frame, 0, sizeof(float) * XSDK_AUDIO_FRAME_FLOATS);
        float* left = frame + XSDK_AUDIO_FRONT_LEFT * XSDK_AUDIO_FRAME_SAMPLES;
        float* right = frame + XSDK_AUDIO_FRONT_RIGHT * XSDK_AUDIO_FRAME_SAMPLES;
        for (int i = 0; i < XSDK_AUDIO_FRAME_SAMPLES; ++i) {
            left[i] = pcm[i * 2] * (1.0f / 32768.0f);
            right[i] = pcm[i * 2 + 1] * (1.0f / 32768.0f);
        }
        xsdk_audio_queue_frame();
    }
    if (dump) std::fclose(dump);
    return 0;
}
}

void plat_log(const char* text) {
    xsdk_log_write("%s", text);      // the SDK keeps it in game:\alien.log
}

namespace {
std::mutex telemetryLock;
std::array<std::array<char,384>,32> telemetry;
unsigned telemetryHead=0,telemetryCount=0;
xsdk_HANDLE telemetryEvent{},telemetryThread{};
bool telemetryStop=false;
uint32_t writeTelemetry(void*){
    for(;;){
        NtWaitForSingleObjectEx(telemetryEvent,1,0,nullptr);
        for(;;){
            std::array<char,384> message;
            {
                std::lock_guard lock(telemetryLock);
                if(!telemetryCount){if(telemetryStop)return 0;break;}
                message=telemetry[telemetryHead];
                telemetryHead=(telemetryHead+1)%telemetry.size();
                --telemetryCount;
            }
            plat_log(message.data());
        }
    }
}
void startTelemetry(){
    if(!NT_SUCCESS(NtCreateEvent(&telemetryEvent,nullptr,1,0)))return;
    if(!NT_SUCCESS(xsdk_thread_create_on(&telemetryThread,1u<<20,writeTelemetry,nullptr,0))){
        NtClose(telemetryEvent);
        telemetryEvent=0;
    }
}
void stopTelemetry(){
    if(!telemetryThread)return;
    {
        std::lock_guard lock(telemetryLock);
        telemetryStop=true;
    }
    NtSetEvent(telemetryEvent,nullptr);
    NtWaitForSingleObjectEx(telemetryThread,1,0,nullptr);
    NtClose(telemetryThread);NtClose(telemetryEvent);
}
}
void plat_log_deferred(const char* text){
    if(!telemetryThread)return;
    {
        std::lock_guard lock(telemetryLock);
        if(telemetryCount==telemetry.size())return;
        auto& next=telemetry[(telemetryHead+telemetryCount)%telemetry.size()];
        std::snprintf(next.data(),next.size(),"%s",text);
        ++telemetryCount;
    }
    NtSetEvent(telemetryEvent,nullptr);
}

// A request the heap cannot meet (a level asking for hundreds of megabytes) names its size and caller in the log.
void* operator new(std::size_t size) {
    for (;;) {
        if (void* p = std::malloc(size ? size : 1)) return p;
        char text[96];
        std::snprintf(text, sizeof text, "out of memory: %u bytes asked from %08x", unsigned(size), unsigned(__builtin_return_address(0)));
        plat_log(text);
        plat_log_memory("out of memory");
        if (auto handler = std::get_new_handler()) handler(); else throw std::bad_alloc();
    }
}
void plat_log_memory(const char* when) {
    MM_QUERY_STATISTICS_RESULT stats{}; stats.size = sizeof stats;
    if (!NT_SUCCESS(MmQueryStatistics(&stats))) return;
    const auto heap = mallinfo();
    char text[160];
    std::snprintf(text, sizeof text, "memory (%s): %u MB free, heap %u MB in use of %u MB", when,
                  unsigned(stats.title.available_pages / 256), unsigned(heap.uordblks >> 20), unsigned(heap.arena >> 20));
    plat_log(text);
}
void plat_init() {
    if (auto f = std::fopen("game:\\input.txt", "r")) {
        plat_log("input.txt: scripted input on top of the controller");
        char text[256];
        while (std::fgets(text, sizeof text, f)) {
            Step s{0, 0, 0, 0, 0, 0, 0};
            if (std::sscanf(text, "%u %u %x %d %d %d %d", &s.from, &s.to, &s.buttons, &s.lx, &s.ly, &s.rx, &s.ry) >= 3) gScript.push_back(s);
        }
        std::fclose(f);
    }
    if (auto f = std::fopen("game:\\exit.txt", "r")) { if (std::fscanf(f, "%u", &gExit) != 1) gExit = 0; std::fclose(f); }
    plat_log("Alien Trilogy 360 starting");
}

std::uint64_t plat_ticks_us() {
    timespec ts{};
    clock_gettime(CLOCK_MONOTONIC, &ts);
    return std::uint64_t(ts.tv_sec) * 1000000u + std::uint64_t(ts.tv_nsec) / 1000u;
}
namespace {
// Lane 0 runs on the calling thread, lane 1 on hardware thread 1 and lane 2 on thread 3 (the idle sibling of the game thread).
struct Lane { xsdk_HANDLE thread = 0, go = 0, done = 0; unsigned index = 0; };
void (*gWork)(void*, unsigned) = nullptr;
void* gWorkContext = nullptr;
Lane gLanes[2];
uint32_t worker(void* arg) {
    Lane* lane = static_cast<Lane*>(arg);
    for (;;) {
        NtWaitForSingleObjectEx(lane->go, 1, 0, nullptr);
        gWork(gWorkContext, lane->index);
        NtSetEvent(lane->done, nullptr);
    }
}
}
void plat_parallel(void (*fn)(void*, unsigned), void* context, unsigned lanes) {
    static const bool ready = [] {
        const unsigned hardware[2] = {1, 3};
        for (unsigned i = 0; i < 2; ++i) {
            gLanes[i].index = i + 1;
            if (!NT_SUCCESS(NtCreateEvent(&gLanes[i].go, nullptr, 1, 0)) || !NT_SUCCESS(NtCreateEvent(&gLanes[i].done, nullptr, 1, 0)) ||
                !NT_SUCCESS(xsdk_thread_create_on(&gLanes[i].thread, 1u << 20, worker, &gLanes[i], hardware[i]))) return false;
        }
        return true;
    }();
    if (lanes < 1) lanes = 1;
    if (lanes > 3) lanes = 3;
    if (!ready) { for (unsigned i = 0; i < lanes; ++i) fn(context, i); return; }
    gWork = fn; gWorkContext = context;
    for (unsigned i = 1; i < lanes; ++i) NtSetEvent(gLanes[i - 1].go, nullptr);
    fn(context, 0);
    for (unsigned i = 1; i < lanes; ++i) NtWaitForSingleObjectEx(gLanes[i - 1].done, 1, 0, nullptr);
}
namespace {
std::uint64_t gSection[ProfCount]{},gFrameSection[ProfCount]{},gMarkAt=0,gFrameAt=0;
PlatSection gMark=ProfLogic;
struct SlowFrame {
    unsigned number{};
    std::uint64_t duration{},section[ProfCount]{};
};
SlowFrame gSlowFrames[8]{};
unsigned gFrameNumber=0,gSlowCount=0;
}
void plat_prof(PlatSection section) {
    const auto now=plat_ticks_us();
    if(gMarkAt){
        const auto elapsed=now-gMarkAt;
        gSection[gMark]+=elapsed;
        gFrameSection[gMark]+=elapsed;
    }
    gMarkAt=now;gMark=section;
}
void plat_prof_frame(){
    const auto now=plat_ticks_us();
    ++gFrameNumber;
    if(gFrameAt&&now-gFrameAt>=24000){
        SlowFrame* entry=nullptr;
        if(gSlowCount<8)entry=&gSlowFrames[gSlowCount++];
        else{
            auto& smallest=*std::min_element(gSlowFrames,gSlowFrames+8,
                [](const SlowFrame& a,const SlowFrame& b){return a.duration<b.duration;});
            if(now-gFrameAt>smallest.duration)entry=&smallest;
        }
        if(entry){
            entry->number=gFrameNumber;
            entry->duration=now-gFrameAt;
            std::copy_n(gFrameSection,ProfCount,entry->section);
        }
    }
    gFrameAt=now;
    std::fill_n(gFrameSection,ProfCount,0);
}
void plat_prof_report(unsigned frames) {
    static const char* const names[ProfCount] = {"logic", "setup", "geometry", "faces", "sprites", "hud", "submit", "present", "rules", "pickups", "enemies", "render_wait"};
    char text[320]; int at = std::snprintf(text, sizeof text, "prof ms/frame:");
    for (int i = 0; i < ProfCount; ++i) { at += std::snprintf(text + at, sizeof text - at, " %s %.1f", names[i], gSection[i] / (frames * 1000.0)); gSection[i] = 0; }
    plat_log_deferred(text);
    for(unsigned n=0;n<gSlowCount;++n){
        const auto& f=gSlowFrames[n];
        at=std::snprintf(text,sizeof text,"frame lento %u: %.1f ms",f.number,f.duration/1000.0);
        for(int i=0;i<ProfCount;++i)if(f.section[i]>=500)
            at+=std::snprintf(text+at,sizeof text-at," %s %.1f",names[i],f.section[i]/1000.0);
        plat_log_deferred(text);
    }
    gSlowCount=0;
    if (gFeeder) {
        XsdkAudioStats audio{}; xsdk_audio_stats(&audio);
        std::snprintf(text, sizeof text, "audio: %u frames played, %u silent (feeder behind), fewest queued %u",
                      unsigned(audio.played), unsigned(audio.silent), unsigned(audio.fewest_queued));
        plat_log_deferred(text);
    }
}
static std::uint64_t gSlept = 0;
std::uint64_t plat_slept_us() { return gSlept; }
void plat_sleep_ms(unsigned ms) { const auto from = plat_ticks_us(); xsdk_thread_sleep(ms); gSlept += plat_ticks_us() - from; }
const char* plat_root() { return "game:"; }
void plat_present(const std::uint32_t* pixels, int width, int height) { xv_present_software(pixels, width, height); }

bool plat_pump(HWND) {
    if (gRumbleUntil && plat_ticks_us() / 1000 >= gRumbleUntil) plat_rumble(0, 0, 0);
    return !gExit || xv_frames() < gExit;
}

PlatPad plat_pad() {
    PlatPad p;
    const unsigned frame = xv_frames();
    INPUT_STATE in{};
    const bool pad = XamInputGetState(0, 0, &in) == ERROR_SUCCESS;
    if (!pad) in = {};
    if (!pad && gScript.empty()) return p;
    p.connected = true;
    const auto x = in.gamepad.buttons;
    // SDL_GamepadButton bit <- XAM button
    const struct { unsigned xam, sdl; } map[] = {
        {INPUT_GAMEPAD_A, 0}, {INPUT_GAMEPAD_B, 1}, {INPUT_GAMEPAD_X, 2}, {INPUT_GAMEPAD_Y, 3},
        {INPUT_GAMEPAD_BACK, 4}, {INPUT_GAMEPAD_START, 6}, {INPUT_GAMEPAD_LEFT_THUMB, 7}, {INPUT_GAMEPAD_RIGHT_THUMB, 8},
        {INPUT_GAMEPAD_LEFT_SHOULDER, 9}, {INPUT_GAMEPAD_RIGHT_SHOULDER, 10}, {INPUT_GAMEPAD_DPAD_UP, 11},
        {INPUT_GAMEPAD_DPAD_DOWN, 12}, {INPUT_GAMEPAD_DPAD_LEFT, 13}, {INPUT_GAMEPAD_DPAD_RIGHT, 14}};
    for (auto& m : map) if (x & m.xam) p.buttons |= 1u << m.sdl;
    p.leftTrigger = in.gamepad.left_trigger > 100;
    p.rightTrigger = in.gamepad.right_trigger > 100;
    auto flip = [](short v) { return short(v == -32768 ? 32767 : -v); };   // XAM's up is positive, SDL's is negative
    p.lx = in.gamepad.thumb_lx; p.ly = flip(in.gamepad.thumb_ly);
    p.rx = in.gamepad.thumb_rx; p.ry = flip(in.gamepad.thumb_ry);
    for (auto& s : gScript) if (frame >= s.from && frame <= s.to) {
        p.buttons |= s.buttons & 0x3fffffff; p.leftTrigger |= !!(s.buttons & 0x40000000); p.rightTrigger |= !!(s.buttons & 0x80000000);
        if (s.lx || s.ly) { p.lx = short(s.lx); p.ly = short(s.ly); }
        if (s.rx || s.ry) { p.rx = short(s.rx); p.ry = short(s.ry); }
    }
    return p;
}

void plat_rumble(float low, float high, unsigned ms) {
    INPUT_VIBRATION v{};
    v.left_motor_speed = static_cast<uint16_t>(low * 65535.0f);
    v.right_motor_speed = static_cast<uint16_t>(high * 65535.0f);
    XamInputSetState(0, 0, &v);
    gRumbleUntil = (low > 0 || high > 0) ? unsigned(plat_ticks_us() / 1000 + ms) : 0;
}

bool plat_audio_start(void (*fill)(void*, short*, unsigned), void* context) {
    if (gFeeder) return false;
    if (!NT_SUCCESS(xsdk_audio_open(0))) { plat_log("audio: xsdk_audio_open failed"); return false; }
    gFill = fill; gContext = context; gStop = false;
    if (!NT_SUCCESS(xsdk_thread_create_on(&gFeeder, 0, feeder, nullptr, 5))) { xsdk_audio_close(); gFeeder = 0; return false; }
    return true;
}
void plat_audio_stop() {
    if (!gFeeder) return;
    gStop = true;
    NtWaitForSingleObjectEx(gFeeder, 1, 0, nullptr);
    NtClose(gFeeder);
    gFeeder = 0;
    xsdk_audio_close();
}

namespace {
// Faults: the kernel calls a vectored handler on the faulting thread (xsdk docs/HARDWARE.md, milestone 40's probe).
// Log where it happened and leave for the dashboard; powerpc addr2line on alien.elf turns the addresses into lines.
struct FaultPointers { const uint32_t* record; const std::uint8_t* context; };
long onFault(FaultPointers* f) {
    const uint32_t code = f->record[0];
    if (code != 0xC0000005u && code != 0xC000001Du && code != 0x80000002u) return 0;   // not a crash: keep searching
    auto word = [&](unsigned at) { uint32_t v; std::memcpy(&v, f->context + at, 4); return v; };
    char text[200];
    std::snprintf(text, sizeof text, "CRASH code %08x at %08x, lr %08x, access %08x", unsigned(code), unsigned(f->record[3]),
                  unsigned(word(0x0C)), unsigned(f->record[4] ? f->record[6] : 0));
    plat_log(text);
    uint32_t stack = word(0x18 + 8 + 4);                                              // r1, low half
    for (int depth = 0; depth < 24 && stack >= 0x10000 && !(stack & 3); ++depth) {
        const uint32_t next = *reinterpret_cast<const uint32_t*>(stack);
        if (next <= stack || next - stack > 0x100000) break;
        std::snprintf(text, sizeof text, "CRASH caller %08x", unsigned(*reinterpret_cast<const uint32_t*>(next + 4)));
        plat_log(text);
        stack = next;
    }
    XamLoaderTerminateTitle();
    return 0;
}
void installFaultHandler() {
    xsdk_HANDLE kernel = 0;
    void* add = nullptr;
    if (XexGetModuleHandle("xboxkrnl.exe", &kernel) || !NT_SUCCESS(XexGetProcedureAddress(kernel, 0x36D, &add)) || !add) {
        plat_log("no fault handler"); return;
    }
    // The kernel takes the handler in both arguments (same probe).
    reinterpret_cast<uint32_t (*)(void*, void*)>(add)(reinterpret_cast<void*>(&onFault), reinterpret_cast<void*>(&onFault));
}
uint32_t gameThread(void*) {
    const int result = plat_run_game();
    char text[64];
    std::snprintf(text, sizeof text, "game returned %d", result);
    plat_log(text);
    return 0;
}
}

int main() {
    plat_init();
    installFaultHandler();
    startTelemetry();
    xv_open();
    // The game's frames and world load use far more stack than the main thread's 1 MB.
    xsdk_HANDLE thread = 0;
    if (!NT_SUCCESS(xsdk_thread_create_on(&thread, 16u << 20, gameThread, nullptr, 2))) { plat_log("cannot start the game thread"); return 1; }
    NtWaitForSingleObjectEx(thread, 1, 0, nullptr);
    stopTelemetry();
    plat_log("exit");
    return 0;
}
