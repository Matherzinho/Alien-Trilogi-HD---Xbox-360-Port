// Headless test platform: virtual clock, frames saved as PPM, input from a script, no audio device.
//   AT_ROOT   folder with GameData            AT_FRAMES  stop after this many presented frames
//   AT_SHOTS  folder for frame dumps          AT_EVERY   dump one frame in this many
//   AT_SCRIPT lines "first last buttons [lx ly rx ry]" (frame numbers; buttons = hex SDL mask, bit 30 LT, bit 31 RT)
#include <cstdio>
#include <cstdlib>
#include <string>
#include <vector>
#include "plat.h"
namespace {
unsigned long long gTime = 0; unsigned gFrame = 0, gLimit = 600, gEvery = 60; std::string gRoot = ".", gShots;
struct Step { unsigned from, to, buttons; int lx, ly, rx, ry; }; std::vector<Step> gScript;
}
void plat_init() {
    if (auto v = std::getenv("AT_ROOT")) gRoot = v;
    if (auto v = std::getenv("AT_FRAMES")) gLimit = std::atoi(v);
    if (auto v = std::getenv("AT_EVERY")) gEvery = std::atoi(v);
    if (auto v = std::getenv("AT_SHOTS")) gShots = v;
    if (auto v = std::getenv("AT_SCRIPT")) if (auto f = std::fopen(v, "r")) {
        char text[256];
        while (std::fgets(text, sizeof text, f)) {
            Step s{0, 0, 0, 0, 0, 0, 0};
            if (std::sscanf(text, "%u %u %x %d %d %d %d", &s.from, &s.to, &s.buttons, &s.lx, &s.ly, &s.rx, &s.ry) >= 3) gScript.push_back(s);
        }
        std::fclose(f);
    }
}
std::uint64_t plat_ticks_us() { gTime += 20; return gTime; }          // virtual: the game runs as fast as the PC can
void plat_sleep_ms(unsigned ms) { gTime += ms * 1000ull; }
const char* plat_root() { return gRoot.c_str(); }
void plat_log(const char* text) { std::fprintf(stderr, "%s\n", text); }
void plat_present(const std::uint32_t* pixels, int width, int height) {
    ++gFrame; gTime += 16667;
    if (gShots.empty() || !gEvery || gFrame % gEvery) return;
    char name[64]; std::snprintf(name, sizeof name, "/frame%06u.ppm", gFrame);
    if (auto f = std::fopen((gShots + name).c_str(), "wb")) {
        std::fprintf(f, "P6\n%d %d\n255\n", width, height);
        for (long i = 0; i < long(width) * height; ++i) { unsigned char rgb[3] = {(unsigned char)(pixels[i] >> 16), (unsigned char)(pixels[i] >> 8), (unsigned char)pixels[i]}; std::fwrite(rgb, 1, 3, f); }
        std::fclose(f);
    }
}
bool plat_pump(HWND) { return gFrame < gLimit; }
PlatPad plat_pad() {
    PlatPad p; p.connected = true;
    for (auto& s : gScript) if (gFrame >= s.from && gFrame <= s.to) {
        p.buttons |= s.buttons & 0x3fffffff; p.leftTrigger |= !!(s.buttons & 0x40000000); p.rightTrigger |= !!(s.buttons & 0x80000000);
        p.lx = short(s.lx); p.ly = short(s.ly); p.rx = short(s.rx); p.ry = short(s.ry);
    }
    return p;
}
void plat_rumble(float, float, unsigned) {}
bool plat_audio_start(void (*)(void*, short*, unsigned), void*) { return true; }
void plat_audio_stop() {}
int main() { plat_init(); return plat_run_game(); }
