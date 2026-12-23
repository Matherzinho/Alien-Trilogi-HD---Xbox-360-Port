// ExplorerGpu on the Xbox 360's Xenos (xsdk). Same drawing rules as the original bgfx renderer
// (decompilation/cpp/ExplorerGpu.cpp): opaque batches, then translucent triangles back to front, then the HUD layer.
// Not ported: depth of field, photo mode filters and multisampling (photo mode and graphics extras only).
#include "xsdk_first.h"
#include "alien_shaders.h"
#include "ExplorerGpu.h"
#include "ExplorerHdTextures.h"
#include "ExplorerCrt.h"
#include "ExplorerDisplay.h"
#include "xbox_video.h"
#include "plat.h"
#include <algorithm>
#include <array>
#include <cmath>
#include <cstdio>
#include <cstring>
#include <deque>
#include <map>
#include <mutex>
#include <string>

extern bool gGpuPresented;       // win.cpp: the GPU already showed this frame
std::uint64_t plat_slept_us();
void plat_prof_report(unsigned frames);
void plat_prof_frame();
#ifdef ALIEN_PGO_GEN
void pgoDump();
#endif
void plat_log(const char* text);
void plat_log_deferred(const char* text);

namespace {
constexpr unsigned ScreenW = 1280, ScreenH = 720, FrameSlots = 3;
constexpr uint32_t VertexBytes = 6u << 20, ArenaBytes = 112u << 20, FenceTimeoutMs = 1000, BeginTimeoutMs = 5000;
static_assert(sizeof(ExplorerGpuVertex) == 36);

struct Texture { XsdkTexture tex{}; uint32_t offset = 0, bytes = 0; bool ok = false; };

struct Device {
    bool tried = false, open = false, headless = false, inFrame = false;
    XsdkShader vs{}, ps{}, psNeutral{};
    bool neutralAvailable=false, neutralShader=false;
    XsdkSamplerState point{}, linear{};
    XsdkDepthStencilState depthWrite{}, depthTest{}, depthNone{}, depthClear{};
    XsdkBlendState blendOff{}, blendAlpha{}, blendAdd{}, blendOver{}, blendMultiply{};
    XsdkRasterState raster{};
    // Textures live in one physical block: xsdk_gpu_alloc hands out whole 64 KB pages.
    volatile uint32_t* arena = nullptr;
    std::map<uint32_t, uint32_t> holes;                                  // offset -> bytes
    std::vector<std::pair<uint32_t, Texture>> retired;                   // fence that must pass first
    volatile uint32_t* vertices[FrameSlots]{};
    uint32_t used = 0, slot = 0, fence[FrameSlots]{};
    Texture white, overlay[FrameSlots], layer[FrameSlots], grade, software[FrameSlots];
    std::vector<unsigned char> overlayRows[FrameSlots];                  // rows with something in them
    XsdkTexture capture{}; volatile uint32_t* captureMemory = nullptr;
    std::vector<unsigned> captureFrames;
        unsigned frames = 0; bool dropped = false;
    // Totals for the periodic "perf:" line in the log.
    uint64_t periodStart = 0, finishStart = 0, finishTime = 0, presentTime = 0, worst = 0, last = 0;
    unsigned calls = 0, tris = 0, textures = 0;
    uint64_t beginAt = 0, drawTime = 0, sleptBefore = 0;
    // The render thread draws the finished frame while the game builds the next one. The GPU ring is its while busy.
    std::mutex memory;                                                   // holes, freed, retired
    std::vector<std::pair<unsigned, Texture>> freed;                     // with the frame that last could use them
    unsigned building = 1, drawing = 0;                                  // frame numbers: the game's, the render thread's
    xsdk_HANDLE thread = 0, go = 0, done = 0;
    bool busy = false;
} X;
thread_local bool gRenderThread = false;
void waitIdle();
unsigned frameInHand() { return gRenderThread ? X.drawing : X.building; }

void logf(const char* format, unsigned value) { char text[160]; std::snprintf(text, sizeof text, format, value); plat_log(text); }

void reclaim() {
    std::lock_guard lock(X.memory);
    auto end = std::remove_if(X.retired.begin(), X.retired.end(), [](auto& entry) {
        if (!xsdk_gpu_fence_done(entry.first)) return false;
        uint32_t offset = entry.second.offset, bytes = entry.second.bytes;
        auto next = X.holes.lower_bound(offset);
        if (next != X.holes.end() && offset + bytes == next->first) { bytes += next->second; next = X.holes.erase(next); }
        if (next != X.holes.begin()) { auto before = std::prev(next); if (before->first + before->second == offset) { before->second += bytes; return true; } }
        X.holes[offset] = bytes;
        return true;
    });
    X.retired.erase(end, X.retired.end());
}

Texture makeTexture(unsigned w, unsigned h, bool tiled) {
    Texture t;
    if (!NT_SUCCESS(xsdk_texture_init(&t.tex, XSDK_FORMAT_A8R8G8B8, w, h, 1, tiled))) return t;
    t.bytes = (t.tex.size_bytes + 4095u) & ~4095u;
    std::lock_guard lock(X.memory);
    for (auto hole = X.holes.begin(); hole != X.holes.end(); ++hole) {
        if (hole->second < t.bytes) continue;
        t.offset = hole->first;
        const uint32_t rest = hole->second - t.bytes;
        X.holes.erase(hole);
        if (rest) X.holes[t.offset + t.bytes] = rest;
        xsdk_texture_attach(&t.tex, X.arena + t.offset / 4);
        t.ok = true;
        return t;
    }
    logf("xenos: texture memory full (%u bytes wanted)", t.bytes);
    return t;
}

void release(Texture& t) {
    if (t.ok) { std::lock_guard lock(X.memory); X.freed.push_back({frameInHand(), t}); }
    t.ok = false;
}

void retire(unsigned frame) {
    std::lock_guard lock(X.memory);
    if (X.freed.empty()) return;
    const uint32_t fence = xsdk_gpu_fence();
    std::erase_if(X.freed, [&](const auto& entry) {
        if (entry.first > frame) return false;
        X.retired.push_back({fence, entry.second});
        return true;
    });
}

void upload(Texture& t, const void* pixels, unsigned rowBytes) {
    xsdk_texture_upload(&t.tex, 0, pixels, rowBytes);
    xsdk_gpu_invalidate(t.tex.address, t.tex.size_bytes);
}

bool open() {
    if (X.tried) return X.open;
    X.tried = true;
    if (!NT_SUCCESS(xsdk_gpu_open())) { plat_log("xenos: xsdk_gpu_open failed"); return false; }
    uint32_t width = 0, height = 0;
    if (!NT_SUCCESS(xsdk_present_open(XSDK_DISPLAY_720P, 3, 1, &width, &height))) {
        plat_log("xenos: no display, drawing off screen");
        X.headless = true;
    }
    if (!NT_SUCCESS(xsdk_shader_load(&X.vs, world_vert.container, world_vert.container_bytes)) ||
        !NT_SUCCESS(xsdk_shader_load(&X.ps, world_frag.container, world_frag.container_bytes))) { plat_log("xenos: shader load failed"); return false; }
    static const XsdkVertexElement layout[] = {
        {.usage = XSDK_USAGE_POSITION, .format = XSDK_VERTEX_FLOAT3, .offset_bytes = 0},
        {.usage = XSDK_USAGE_TEXCOORD, .format = XSDK_VERTEX_FLOAT2, .offset_bytes = 12},
        {.usage = XSDK_USAGE_COLOR, .format = XSDK_VERTEX_FLOAT4, .offset_bytes = 20},
    };
    static const uint32_t stride = sizeof(ExplorerGpuVertex);
    X.neutralAvailable=NT_SUCCESS(xsdk_shader_load(&X.psNeutral,world_neutral_frag.container,world_neutral_frag.container_bytes));
    if (!NT_SUCCESS(xsdk_shader_set_vertex_layout(&X.vs, layout, 3, &stride))) { plat_log("xenos: vertex layout failed"); return false; }

    X.arena = xsdk_gpu_alloc(ArenaBytes);
    for (auto& v : X.vertices) v = xsdk_gpu_alloc(VertexBytes);
    if (!X.arena||std::any_of(std::begin(X.vertices),std::end(X.vertices),[](auto* v){return !v;})) { plat_log("xenos: out of GPU memory"); return false; }
    X.holes[0] = ArenaBytes;

    XsdkSampler sampler{};
    sampler.mag_filter = sampler.min_filter = XSDK_FILTER_POINT;
    sampler.mip_filter = XSDK_FILTER_POINT;
    sampler.address_u = sampler.address_v = XSDK_ADDRESS_CLAMP;
    xsdk_texture_sampler_state(&X.point, &sampler);
    sampler.mag_filter = sampler.min_filter = XSDK_FILTER_LINEAR;
    xsdk_texture_sampler_state(&X.linear, &sampler);

    XsdkDepthStencil d{};
    d.depth_test = true; d.depth_write = true; d.depth_compare = XSDK_COMPARE_LESS;
    xsdk_gpu_depth_stencil_state(&X.depthWrite, &d);
    d.depth_write = false;
    xsdk_gpu_depth_stencil_state(&X.depthTest, &d);
    d.depth_write = true; d.depth_compare = XSDK_COMPARE_ALWAYS;
    xsdk_gpu_depth_stencil_state(&X.depthClear, &d);
    d.depth_test = false; d.depth_write = false;
    xsdk_gpu_depth_stencil_state(&X.depthNone, &d);

    auto blend = [](XsdkBlendState& state, uint32_t source, uint32_t dest) {
        const XsdkBlend setting{source, dest, XSDK_BLEND_OP_ADD, source, dest, XSDK_BLEND_OP_ADD, XSDK_WRITE_ALL, false};
        xsdk_gpu_blend_state(&state, &setting);
    };
    blend(X.blendOff, XSDK_BLEND_ONE, XSDK_BLEND_ZERO);
    blend(X.blendAlpha, XSDK_BLEND_SRC_ALPHA, XSDK_BLEND_ONE_MINUS_SRC_ALPHA);
    blend(X.blendAdd, XSDK_BLEND_ONE, XSDK_BLEND_ONE);
    blend(X.blendOver, XSDK_BLEND_ONE, XSDK_BLEND_ONE_MINUS_SRC_ALPHA);        // premultiplied, as the HUD layer
    const XsdkBlend multiply{XSDK_BLEND_ZERO, XSDK_BLEND_SRC_COLOR, XSDK_BLEND_OP_ADD, XSDK_BLEND_ZERO, XSDK_BLEND_ONE,
                             XSDK_BLEND_OP_ADD, XSDK_WRITE_ALL, false};
    xsdk_gpu_blend_state(&X.blendMultiply, &multiply);
    const XsdkRaster raster{XSDK_CULL_NONE, false, 0.0f, 0.0f, XSDK_FILL_SOLID};
    xsdk_gpu_raster_state(&X.raster, &raster);

    X.white = makeTexture(8, 8, true);
    const std::vector<unsigned> white(64, 0xffffffffu);
    upload(X.white, white.data(), 32);
    X.grade = makeTexture(256, 1, false);
    std::vector<unsigned> ramp(256);
    for (unsigned i = 0; i < 256; ++i) ramp[i] = 0xff000000u | i * 0x010101u;
    upload(X.grade, ramp.data(), 1024);

    if (auto f = std::fopen("game:\\capture.txt", "r")) {           // test hook: frame numbers to save as shot-N.ppm
        unsigned n;
        while (std::fscanf(f, "%u", &n) == 1) X.captureFrames.push_back(n);
        std::fclose(f);
    }
    X.open = true;
    return true;
}

// Copies vertices into this frame's buffer and draws them with the current state.
void drawVertices(const ExplorerGpuVertex* v, unsigned count) {
    const uint32_t bytes = count * sizeof(ExplorerGpuVertex);
    if (X.used + bytes > VertexBytes) { if (!X.dropped) { X.dropped = true; plat_log("xenos: frame vertex budget exceeded"); } return; }
    volatile uint32_t* memory = X.vertices[X.slot] + X.used / 4;
    const uint32_t* words = reinterpret_cast<const uint32_t*>(v);
    volatile uint64_t* wide = reinterpret_cast<volatile uint64_t*>(memory);   // the offset is a multiple of 32
    uint32_t i = 0;
    for (; i + 2 <= bytes / 4; i += 2) { uint64_t pair; __builtin_memcpy(&pair, words + i, 8); wide[i / 2] = pair; }
    for (; i < bytes / 4; ++i) memory[i] = words[i];
    const uint32_t address = xsdk_gpu_address(memory);
    xsdk_gpu_invalidate(address, bytes);
    xsdk_gpu_set_vertices(0, address, bytes);
    xsdk_gpu_draw(XSDK_PRIMITIVE_TRIANGLE_LIST, count);
    X.used += (bytes + 31u) & ~31u;
}

struct State { float width = ScreenW, height = ScreenH, fog = 0, exponent = 1, fogScale = 1, grade = 0; };
void constants(const State& s) {
    const float screen[4] = {s.width, s.height, s.fog, 0}, light[4] = {s.exponent, s.fogScale, s.grade, 0};
    xsdk_gpu_set_vertex_constants(WORLD_VERT_PUSH, screen, WORLD_VERT_PUSH_REGISTERS);
    if(X.neutralShader)xsdk_gpu_set_pixel_constants(WORLD_NEUTRAL_FRAG_PUSH,light,WORLD_NEUTRAL_FRAG_PUSH_REGISTERS);
    else xsdk_gpu_set_pixel_constants(WORLD_FRAG_PUSH,light,WORLD_FRAG_PUSH_REGISTERS);
}
void bind(const Texture& t, const XsdkSamplerState& sampler) { xsdk_gpu_set_texture(WORLD_FRAG_SAMPLER_0_0, &(t.ok ? t : X.white).tex, &sampler); }

void quad(float left, float top, float right, float bottom, float u, float v, float r, float g, float b, float a) {
    const ExplorerGpuVertex q[6] = {{left, top, 32, 0, 0, r, g, b, a}, {right, top, 32, u, 0, r, g, b, a}, {right, bottom, 32, u, v, r, g, b, a},
                                    {left, top, 32, 0, 0, r, g, b, a}, {right, bottom, 32, u, v, r, g, b, a}, {left, bottom, 32, 0, v, r, g, b, a}};
    drawVertices(q, 6);
}

// Waits for this slot's last frame, then sets the target, black with far depth, and the shared state.
std::uint64_t lastFenceWait=0;
void beginDraw(bool neutral=false) {
    const auto started=plat_ticks_us();
    if (X.fence[X.slot]) xsdk_gpu_wait(X.fence[X.slot], FenceTimeoutMs);
    lastFenceWait=plat_ticks_us()-started;
    reclaim();
    X.used = 0;
    xsdk_gpu_set_target(ScreenW, ScreenH);
    X.neutralShader=neutral&&X.neutralAvailable;
    xsdk_gpu_set_shaders(&X.vs,X.neutralShader?&X.psNeutral:&X.ps);
    xsdk_built_shader_set_literals(&world_vert);
    xsdk_built_shader_set_literals(X.neutralShader?&world_neutral_frag:&world_frag);
    xsdk_gpu_set_raster(&X.raster);
    if(!X.neutralShader)xsdk_gpu_set_texture(WORLD_FRAG_SAMPLER_0_1,&X.grade.tex,&X.point);
    // Clear by drawing: XAM's Guide can draw into eDRAM between frames.
    constants(State{});
    xsdk_gpu_set_depth_stencil(&X.depthClear);
    xsdk_gpu_set_blend(&X.blendOff);
    bind(X.white, X.point);
    // Depth is (z-32)/z: a very distant quad leaves the far value in the depth buffer.
    constexpr float Far = 1e9f;
    const ExplorerGpuVertex clear[6] = {{0, 0, Far, 0, 0, 0, 0, 0, 1}, {ScreenW, 0, Far, 1, 0, 0, 0, 0, 1}, {ScreenW, ScreenH, Far, 1, 1, 0, 0, 0, 1},
                                        {0, 0, Far, 0, 0, 0, 0, 0, 1}, {ScreenW, ScreenH, Far, 1, 1, 0, 0, 0, 1}, {0, ScreenH, Far, 0, 1, 0, 0, 0, 1}};
    drawVertices(clear, 6);
}

// Reads eDRAM back (keeping it for the present) into 0xAARRGGBB pixels.
bool grab(std::vector<uint32_t>& pixels) {
    if (!X.captureMemory) {
        if (!NT_SUCCESS(xsdk_texture_init(&X.capture, XSDK_FORMAT_A8R8G8B8, ScreenW, ScreenH, 1, true))) return false;
        X.captureMemory = xsdk_gpu_alloc(X.capture.size_bytes);
        if (!X.captureMemory) return false;
        xsdk_texture_attach(&X.capture, X.captureMemory);
    }
    xsdk_gpu_set_resolve_clears(false, false);
    xsdk_gpu_resolve_texture(&X.capture, 0xFF000000);
    xsdk_gpu_set_resolve_clears(true, true);
    xsdk_gpu_wait(xsdk_gpu_fence(), FenceTimeoutMs);
    pixels.resize(size_t(ScreenW) * ScreenH);
    xsdk_texture_download_rows(&X.capture, 0, 0, ScreenH, pixels.data(), ScreenW * 4);
    return true;
}

// Test hook (PPM) and photo mode's screenshots (32-bit top-down BMP, little-endian fields and pixels).
void saveCapture(const char* path, bool bmp) {
    std::vector<uint32_t> pixels;
    if (!grab(pixels)) return;
    auto f = std::fopen(path, "wb");
    if (!f) return;
    if (bmp) {
        unsigned char header[54] = {'B', 'M'};
        auto put = [&](unsigned at, uint32_t v) { for (int i = 0; i < 4; ++i) header[at + i] = v >> (8 * i) & 255; };
        put(2, 54 + ScreenW * ScreenH * 4); put(10, 54); put(14, 40); put(18, ScreenW); put(22, 0u - ScreenH);
        header[26] = 1; header[28] = 32;
        std::fwrite(header, 1, sizeof header, f);
        for (auto& p : pixels) p = __builtin_bswap32(p | 0xff000000u);
        std::fwrite(pixels.data(), 4, pixels.size(), f);
    } else {
        std::fprintf(f, "P6\n%u %u\n255\n", ScreenW, ScreenH);
        std::vector<unsigned char> row(ScreenW * 3);
        for (unsigned y = 0; y < ScreenH; ++y) {
            for (unsigned x = 0; x < ScreenW; ++x) {
                const uint32_t p = pixels[size_t(y) * ScreenW + x];
                row[x * 3] = p >> 16; row[x * 3 + 1] = p >> 8; row[x * 3 + 2] = p;
            }
            std::fwrite(row.data(), 1, row.size(), f);
        }
    }
    std::fclose(f);
}

constexpr unsigned Period = 300;
void perf() {
    const uint64_t now = plat_ticks_us();
    if (X.last) X.worst = std::max(X.worst, now - X.last);
    X.last = now;
    if (!X.periodStart) { X.periodStart = now; return; }
    if (X.frames % Period) return;
    char text[260];
    const uint64_t slept = plat_slept_us();
    std::snprintf(text, sizeof text, "perf: frame %u: %.1f fps, worst %.1f ms, submit %.1f ms, wait+present %.1f ms, %u draws, %u tris, %u new textures; per frame: game draw %.1f ms, sleep %.1f ms",
                  X.frames, Period * 1e6 / double(now - X.periodStart), X.worst / 1000.0, X.finishTime / (Period * 1000.0), X.presentTime / (Period * 1000.0),
                  X.calls / Period, X.tris / Period, X.textures, X.drawTime / (Period * 1000.0), (slept - X.sleptBefore) / (Period * 1000.0));
    X.drawTime = 0; X.sleptBefore = slept;
    plat_log_deferred(text);
    plat_prof_report(Period);
#ifdef ALIEN_PGO_GEN
    if (X.frames % (Period * 4) == 0) pgoDump();
#endif
    if (!X.headless) { static uint32_t before = 0; XsdkPresentStats shown{}; xsdk_present_stats(&shown); char more[96]; std::snprintf(more, sizeof more, "display: %u vblanks missed in this window", unsigned(shown.missed - before)); plat_log_deferred(more); before = shown.missed; }
    X.periodStart = now; X.worst = X.finishTime = X.presentTime = 0; X.calls = X.tris = X.textures = 0;
}

struct RenderProfile {
    unsigned frame{};
    std::uint64_t preparation{}, encode{}, present{}, fence{}, bufferWait{}, resolve{}, flip{};
};
RenderProfile lastRender{},slowRender{};
void endDraw(std::string& shot) {
    ++X.frames;
    const uint64_t presentStart = plat_ticks_us();
    if (X.finishStart) X.finishTime += presentStart - X.finishStart;
    X.finishStart = 0;
    if (std::find(X.captureFrames.begin(), X.captureFrames.end(), X.frames) != X.captureFrames.end()) {
        char path[64];
        std::snprintf(path, sizeof path, "game:\\shot-%u.ppm", X.frames);
        saveCapture(path, false);
    }
    if (!shot.empty()) { saveCapture(shot.c_str(), true); shot.clear(); }
    uint32_t address = 0;
    lastRender.bufferWait=lastRender.resolve=lastRender.flip=0;
    if(!X.headless){
        const auto bufferStart=plat_ticks_us();
        const auto status=xsdk_present_begin(&address,BeginTimeoutMs);
        const auto bufferReady=plat_ticks_us();
        lastRender.bufferWait=bufferReady-bufferStart;
        if(NT_SUCCESS(status)){
            xsdk_gpu_resolve(address,ScreenW,ScreenH,0xFF000000);
            const auto resolved=plat_ticks_us();
            lastRender.resolve=resolved-bufferReady;
            xsdk_present_end();
            lastRender.flip=plat_ticks_us()-resolved;
        }
    }                              // without a display (Xenia) the game's own limiter paces the frames
    X.fence[X.slot] = xsdk_gpu_fence();
    X.slot = (X.slot + 1) % FrameSlots;
    const auto presentUs=plat_ticks_us()-presentStart;
    lastRender.present=presentUs;
    X.presentTime+=presentUs;
    retire(frameInHand());
}

// Uploads a screen-sized CPU layer: only the rows that hold something now or held something before.
void uploadLayer(Texture& t, std::vector<unsigned char>& rows, uint32_t* pixels, unsigned w, unsigned h, bool opaque) {
    if (!t.ok || t.tex.width != w || t.tex.height != h) {
        release(t);
        t = makeTexture(w, h, false);
        rows.assign(h, 1);
        if (!t.ok) return;
    }
    unsigned from = h, changed = 0;
    for (unsigned y = 0; y <= h; ++y) {
        bool copy = false;
        if (y < h) {
            uint32_t* row = pixels + size_t(y) * w;
            uint32_t any = 0;
            if (!opaque) {
                uint64_t bits = 0;
                unsigned x = 0;
                for (; x + 8 <= w; x += 8) {
                    __builtin_prefetch(row + x + 256);   // 1 KB ahead: the scan waits on memory, not on the CPU
                    uint64_t q[4]; __builtin_memcpy(q, row + x, 32);
                    bits |= q[0] | q[1] | q[2] | q[3];
                }
                for (; x < w; ++x) bits |= row[x];
                if (!bits) {
                    copy = rows[y];
                    rows[y] = 0;
                    if (copy) { if (from == h) from = y; }
                    else if (from != h) { xsdk_texture_upload_rows(&t.tex, 0, from, y - from, pixels + size_t(from) * w, w * 4); from = h; ++changed; }
                    continue;
                }
            }
            // GDI leaves alpha at 0 where it draws: those pixels are solid. One pass marks them and finds empty rows.
            for (unsigned x = 0; x < w; ++x) {
                uint32_t pixel = row[x];
                if (opaque || (pixel && (pixel >> 24) < 0x80 && (pixel & 0xffffff))) row[x] = pixel |= 0xff000000u;
                any |= pixel;
            }
            copy = any || rows[y];
            rows[y] = any != 0;
        }
        if (copy) { if (from == h) from = y; }
        else if (from != h) {
            xsdk_texture_upload_rows(&t.tex, 0, from, y - from, pixels + size_t(from) * w, w * 4);
            from = h; ++changed;
        }
    }
    if (changed) xsdk_gpu_invalidate(t.tex.address, t.tex.size_bytes);
}
}

bool xv_open() { return open(); }
unsigned xv_frames() { return X.frames; }
bool xv_display_paced() { return X.open && !X.headless; }

void xv_present_software(const std::uint32_t* pixels, int width, int height) {
    if (!open() || width <= 0 || height <= 0) return;
    waitIdle();
    beginDraw();
    Texture& t = X.software[X.slot];
    if (!t.ok || t.tex.width != unsigned(width) || t.tex.height != unsigned(height)) { release(t); t = makeTexture(width, height, false); }
    if (t.ok) {
        std::vector<uint32_t> row(width);
        for (int y = 0; y < height; ++y) {
            for (int x = 0; x < width; ++x) row[x] = pixels[size_t(y) * width + x] | 0xff000000u;
            xsdk_texture_upload_rows(&t.tex, 0, y, 1, row.data(), width * 4);
        }
        xsdk_gpu_invalidate(t.tex.address, t.tex.size_bytes);
        State s; s.width = float(width); s.height = float(height);
        constants(s);
        xsdk_gpu_set_depth_stencil(&X.depthNone);
        xsdk_gpu_set_blend(&X.blendOff);
        bind(t, X.linear);
        quad(0, 0, float(width), float(height), 1, 1, 1, 1, 1, 1);
    }
    std::string none;
    endDraw(none);
    X.drawing = X.building++;
    retire(X.drawing);
    gGpuPresented = true;
    perf();
}

struct HudSprite { Texture texture; std::array<ExplorerGpuVertex, 6> vertices; bool smooth=false; };
struct Batch { Texture texture; bool fog, additive; std::vector<ExplorerGpuVertex> vertices; };
struct Transparent { Texture texture; std::array<ExplorerGpuVertex, 3> vertices; bool fog, additive; float depth; };
struct ImageDraw { unsigned slot; const unsigned* pixels; unsigned w, h; std::array<ExplorerGpuVertex, 6> vertices; std::vector<unsigned> copy; };
struct Scene {
    unsigned width = 0, height = 0, targetWidth = 0, targetHeight = 0, filtering = 0;
    HDC dc = nullptr; HBITMAP bitmap = nullptr; HGDIOBJ oldBitmap = nullptr; unsigned* pixels = nullptr;
    float muzzleGlow = 0;
    float flash = 0, brightness = 1, fogScale = 1, hudAlpha = 0;
    bool crt = false, grade = false, gradeDirty = false, opaque = false, smoothEffects = false;
    unsigned fade = 255;
    std::array<unsigned char, 256> gradeCurve{};
    std::vector<unsigned> hudPixels; unsigned hudWidth = 0, hudHeight = 0;
    std::vector<HudSprite> hudSprites;
    std::vector<ImageDraw> imageDraws;
    std::map<std::pair<const void*, unsigned>, Batch> batches;           // kept between frames so their memory is reused
    std::vector<Transparent> transparent;
    std::map<std::pair<const void*, unsigned>, Batch> batches1;          // the second core's opaque faces
    std::vector<XsdkTexture> stale;                                      // new texels the GPU's cache must drop
    std::string shot;
};

struct ExplorerGpu::Impl : Scene {                                       // the Scene it is: the one being built
    Scene job;                                                           // the one the render thread has
    unsigned calls = 0, tris = 0;
    struct Lane { const void* lastTexture = nullptr; bool lastFog = false; Batch* lastBatch = nullptr; };
    Lane lanes[2];
    std::mutex textureLock;
    Texture crtMask; unsigned crtHeight = 0;
    std::map<const std::vector<unsigned>*, Texture> textures;
    std::map<std::array<uint64_t, 2>, Texture> hudTextures;
    struct Image { Texture texture[FrameSlots]; uint32_t hash[FrameSlots]{}; };
    std::array<Image, 9> images;  // 0..7 interface, 8 vídeo
    std::vector<unsigned> scratch;
    // After this frame slot's fence: the slot's copy is free to write.
    void drawImage(const ImageDraw& d,bool reuseTexture) {
        Image& image = images[d.slot];
        Texture& t = image.texture[X.slot];
        if(reuseTexture&&t.ok){
            draw(t,d.vertices.data(),6,d.slot==8?X.linear:X.point);
            return;
        }
        uint32_t hash = 2166136261u ^ (d.w * 65537u + d.h);
        {
            uint32_t a = hash, b = hash ^ 0x9e3779b9u, c = hash ^ 0x85ebca6bu, e = hash ^ 0xc2b2ae35u;
            size_t i = 0, count = size_t(d.w) * d.h;
            for (; i + 4 <= count; i += 4) {
                __builtin_prefetch(d.pixels + i + 256);
                a = (a ^ d.pixels[i]) * 16777619u; b = (b ^ d.pixels[i + 1]) * 16777619u;
                c = (c ^ d.pixels[i + 2]) * 16777619u; e = (e ^ d.pixels[i + 3]) * 16777619u;
            }
            for (; i < count; ++i) a = (a ^ d.pixels[i]) * 16777619u;
            hash = a ^ (b << 7 | b >> 25) ^ (c << 13 | c >> 19) ^ (e << 19 | e >> 13);
        }
        const bool fresh = !t.ok || t.tex.width != d.w || t.tex.height != d.h;
        if (fresh) { release(t); t = makeTexture(d.w, d.h, false); }
        if (!t.ok) return;
        if (fresh || image.hash[X.slot] != hash) {
            scratch.resize(size_t(d.w) * d.h);
            for (size_t i = 0; i < scratch.size(); ++i) scratch[i] = (d.slot == 8 || d.pixels[i]) ? d.pixels[i] | 0xff000000u : 0u;
            upload(t, scratch.data(), d.w * 4);
            image.hash[X.slot] = hash;
        }
        draw(t, d.vertices.data(), 6, d.slot == 8 ? X.linear : X.point);
    }

    std::array<Texture,4> attachmentHd{};
    bool attachmentRemasterChecked=false;
    unsigned attachmentRemasterSeen=0;
    struct SpriteRead {
        const std::vector<unsigned>* key;
        unsigned offset,width,height,generation;
        std::vector<unsigned> pixels;
    };
    std::mutex spriteReadLock;
    std::deque<SpriteRead> spriteReads,spriteReady;
    std::string spritePackPath;
    xsdk_HANDLE spriteEvent{},spriteThread{};
    bool spriteStop=false,spriteStreaming=true;
    unsigned spriteGeneration=0,spriteUpgraded=0;
    static uint32_t readSprites(void* context){
        auto& self=*static_cast<Impl*>(context);
        FILE* file=nullptr;
        for(;;){
            NtWaitForSingleObjectEx(self.spriteEvent,1,0,nullptr);
            for(;;){
                SpriteRead request{};
                {
                    std::lock_guard lock(self.spriteReadLock);
                    if(self.spriteStop){if(file)std::fclose(file);return 0;}
                    if(self.spriteReads.empty())break;
                    request=std::move(self.spriteReads.front());
                    self.spriteReads.pop_front();
                }
                if(!file)file=std::fopen(self.spritePackPath.c_str(),"rb");
                if(!file||std::fseek(file,request.offset,SEEK_SET))continue;
                request.pixels.resize(size_t(request.width)*request.height);
                if(std::fread(request.pixels.data(),sizeof(unsigned),request.pixels.size(),file)!=request.pixels.size())continue;
                std::lock_guard lock(self.spriteReadLock);
                if(request.generation==self.spriteGeneration&&self.spriteReady.size()<64)
                    self.spriteReady.push_back(std::move(request));
            }
        }
    }
    void startSpriteReader(){
        if(!NT_SUCCESS(NtCreateEvent(&spriteEvent,nullptr,1,0)))return;
        if(!NT_SUCCESS(xsdk_thread_create_on(&spriteThread,1u<<20,readSprites,this,0))){
            NtClose(spriteEvent);spriteEvent=0;
        }
    }
    void stopSpriteReader(){
        if(!spriteThread)return;
        {
            std::lock_guard lock(spriteReadLock);
            spriteStop=true;
        }
        NtSetEvent(spriteEvent,nullptr);
        NtWaitForSingleObjectEx(spriteThread,1,0,nullptr);
        NtClose(spriteThread);NtClose(spriteEvent);
    }
    void requestSprite(const std::vector<unsigned>& pixels,unsigned width,unsigned height){
        const auto offset=ExplorerHdTextures::current().fullSpriteOffset(pixels,width,height);
        if(!offset)return;
        {
            std::lock_guard lock(spriteReadLock);
            if(spriteReads.size()>=64)return;
            spriteReads.push_back({&pixels,offset,width*2,height*2,spriteGeneration,{}});
        }
        NtSetEvent(spriteEvent,nullptr);
    }
    void applySpriteRead(){
        SpriteRead ready{};
        {
            std::lock_guard lock(spriteReadLock);
            if(spriteReady.empty())return;
            ready=std::move(spriteReady.front());
            spriteReady.pop_front();
        }
        auto found=textures.find(ready.key);
        const auto bytes=ready.pixels.size()*sizeof(unsigned);
        if(found==textures.end()||hdBytes+bytes>(40u<<20))return;
        auto replacement=makeTexture(ready.width,ready.height,true);
        if(!replacement.ok)return;
        xsdk_texture_upload(&replacement.tex,0,ready.pixels.data(),ready.width*4);
        stale.push_back(replacement.tex);
        release(found->second);
        found->second=replacement;
        hdBytes+=bytes;
        ++hdSprites;++spriteUpgraded;++X.textures;
    }
    std::mutex hdLock;
    unsigned hdBytes=0,hdPages=0,hdSprites=0;
    unsigned enemyHd=0,enemyOriginal=0;
    unsigned hdUnmatched=0,hdLimited=0,hdFailed=0;
    std::vector<unsigned> hdPixels;
    Texture convert(const std::vector<unsigned>& data, unsigned w, unsigned h, bool attachment=false,bool allowHd=true) {
        if(allowHd&&ExplorerHdTextures::current().on()){
            std::lock_guard guard(hdLock);
            bool sprite=false;
            const bool page=ExplorerHdTextures::current().isPage(&data);
            const bool indexed=page&&ExplorerHdTextures::current().offset(&data);
            if(page&&!indexed)++hdUnmatched;
            if(indexed&&hdBytes>=(40u<<20))++hdLimited;
            // Reservar espaço para os buffers de tela e as texturas originais.
            if(hdBytes<(40u<<20)&&ExplorerHdTextures::current().read(data,w,h,hdPixels,sprite)){
                auto t=makeTexture(2*w,2*h,true);
                if(t.ok){
                    xsdk_texture_upload(&t.tex,0,hdPixels.data(),8*w);
                    stale.push_back(t.tex);
                    hdBytes+=t.bytes;
                    unsigned& counter=sprite?hdSprites:hdPages;
                    if(++counter==1)plat_log(sprite?"HD02: sprite":"HD02: page");
                    ++X.textures;
                    return t;
                }
            }
            if(indexed&&hdBytes<(40u<<20))++hdFailed;
        }
        if(attachment&&ExplorerHdTextures::current().on()&&w&&h&&w<=256&&h<=256&&data.size()==size_t(w)*h){
            // Interpola a cobertura e as cores opacas para suavizar a ampliação em tela cheia.
            constexpr unsigned factor=3;
            const unsigned width=w*factor,height=h*factor;
            std::vector<unsigned> scaled(size_t(width)*height);
            for(unsigned y=0;y<height;++y)for(unsigned x=0;x<width;++x){
                const unsigned sx=x?x-1:0,sy=y?y-1:0;
                const unsigned x0=sx/factor,y0=sy/factor;
                const unsigned x1=std::min(w-1,x0+1),y1=std::min(h-1,y0+1);
                const unsigned fx=sx%factor,fy=sy%factor;
                const unsigned samples[]={data[size_t(y0)*w+x0],data[size_t(y0)*w+x1],
                                          data[size_t(y1)*w+x0],data[size_t(y1)*w+x1]};
                const unsigned weights[]={(factor-fx)*(factor-fy),fx*(factor-fy),
                                          (factor-fx)*fy,fx*fy};
                unsigned alpha=0,red=0,green=0,blue=0;
                for(unsigned i=0;i<4;++i){
                    const unsigned color=samples[i],weight=weights[i]*(color>>24);
                    alpha+=weight;
                    red+=weight*(color>>16&255);
                    green+=weight*(color>>8&255);
                    blue+=weight*(color&255);
                }
                if(alpha)scaled[size_t(y)*width+x]=(alpha/9)<<24|(red/alpha)<<16|(green/alpha)<<8|blue/alpha;
            }
            const auto enlarged=convert(scaled,width,height,false,false);
            if(enlarged.ok)return enlarged;
        }
        ++X.textures;
        Texture t = makeTexture(w, h, true);
        if (!t.ok || data.size() < size_t(w) * h) return t;
        // Transparent PS1 texels keep magenta: give them the neighbours' colour so filtering cannot show the key.
        auto copy = data;
        for (unsigned y = 0; y < h; ++y) for (unsigned x = 0; x < w; ++x) {
            const size_t i = size_t(y) * w + x;
            if (copy[i] >> 24) continue;
            unsigned red = 0, green = 0, blue = 0, count = 0;
            for (int dy = -1; dy <= 1; ++dy) for (int dx = -1; dx <= 1; ++dx) {
                const int nx = int(x) + dx, ny = int(y) + dy;
                if (nx < 0 || ny < 0 || nx >= int(w) || ny >= int(h)) continue;
                const unsigned c = data[size_t(ny) * w + nx];
                if (!(c >> 24)) continue;
                red += c >> 16 & 255; green += c >> 8 & 255; blue += c & 255; ++count;
            }
            copy[i] = count ? (red / count) << 16 | (green / count) << 8 | blue / count : 0;
        }
        xsdk_texture_upload(&t.tex, 0, copy.data(), w * 4);
        stale.push_back(t.tex);
        return t;
    }
    // By address, as the original: invalidate() is called when the pixel owners change.
    Texture texture(const std::vector<unsigned>* data, unsigned w = 256, unsigned h = 256) {
        if (!data) return X.white;
        auto found = textures.find(data);
        if (found != textures.end()) return found->second;
        Texture t = convert(*data, w, h);
        textures.emplace(data, t);
        return t;
    }
    Batch& batch(const std::vector<unsigned>* key, const Texture& t, bool fog, bool additive) {
        auto& b = batches[{key, unsigned(!fog) | unsigned(additive) << 1}];
        b.texture = t; b.fog = fog; b.additive = additive;
        return b;
    }
    State state(bool world, bool fog) const {
        State s; s.width = float(job.width); s.height = float(job.height);
        if (world) { s.fog = fog ? 1.f : 0.f; s.exponent = job.brightness; s.fogScale = job.fogScale; s.grade = job.grade ? 1.f : 0.f; }
        return s;
    }
    void draw(const Texture& t, const ExplorerGpuVertex* v, unsigned count, const XsdkSamplerState& sampler) {
        if (!count) return;
        bind(t, sampler);
        drawVertices(v, count);
        ++calls; tris += count / 3;
    }
    static void releaseDib(Scene& s) {
        if (s.dc) { SelectObject(s.dc, s.oldBitmap); DeleteObject(s.bitmap); DeleteDC(s.dc); }
        s.dc = nullptr; s.bitmap = nullptr; s.pixels = nullptr;
    }
    void submit();
};

namespace {
void waitIdle() {
    if (!X.busy) return;
    NtWaitForSingleObjectEx(X.done, 1, 0, nullptr);
    X.busy = false;
}
void (*gSubmit)(void*) = nullptr;
void* gImpl = nullptr;
uint32_t renderThread(void*) {
    gRenderThread = true;
    for (;;) {
        NtWaitForSingleObjectEx(X.go, 1, 0, nullptr);
        gSubmit(gImpl);
        NtSetEvent(X.done, nullptr);
    }
}
bool startRenderThread() {
    if (X.thread) return true;
    if (!NT_SUCCESS(NtCreateEvent(&X.go, nullptr, 1, 0)) || !NT_SUCCESS(NtCreateEvent(&X.done, nullptr, 1, 0)) ||
        !NT_SUCCESS(xsdk_thread_create_on(&X.thread, 1u << 20, renderThread, nullptr, 4))) {
        plat_log("xenos: no render thread"); X.thread = 0; return false;
    }
    return true;
}
}

ExplorerGpu::ExplorerGpu() : p(std::make_unique<Impl>()) {}
ExplorerGpu::~ExplorerGpu() {
    waitIdle();
    p->stopSpriteReader();
    Impl::releaseDib(*p);
    Impl::releaseDib(p->job);
    if(X.open){
        invalidate();
        for(auto& texture:p->attachmentHd)release(texture);
        release(p->crtMask);
    }
}
bool ExplorerGpu::initialize(HWND,const std::filesystem::path& root,unsigned,bool){
    if(!open()||!startRenderThread())return false;
    p->spritePackPath=(root/"hd360.bin").string();
    p->startSpriteReader();
    return true;
}
void ExplorerGpu::streamEnemySprites(bool enabled){p->spriteStreaming=enabled;}
std::vector<unsigned> ExplorerGpu::supportedAntialiasing() const { return {0}; }
unsigned ExplorerGpu::setAntialiasing(unsigned) { return 0; }
unsigned ExplorerGpu::antialiasing() const { return 0; }
void ExplorerGpu::setTextureFiltering(unsigned value) { p->filtering = std::min(value, 1u); }
unsigned ExplorerGpu::textureFiltering() const { return p->filtering; }
void ExplorerGpu::setVsync(bool) {}
void ExplorerGpu::damageFlash(float amount) { p->flash = std::clamp(amount, 0.f, 1.f); }
void ExplorerGpu::setCrt(bool on) { p->crt = on; }
void ExplorerGpu::setBrightness(float value) { p->brightness = std::clamp(value, .4f, 2.f); }
void ExplorerGpu::setFogScale(float value) { p->fogScale = std::clamp(value, 1.f, 4.f); }
void ExplorerGpu::setGrade(const unsigned char* curve, bool on) {
    p->grade = on;
    if (!std::equal(curve, curve + 256, p->gradeCurve.begin())) { std::copy(curve, curve + 256, p->gradeCurve.begin()); p->gradeDirty = true; }
}
void ExplorerGpu::setDepthOfField(float) {}
void ExplorerGpu::setPhotoFilter(unsigned) {}
void ExplorerGpu::screenshot(const std::filesystem::path& path) { p->shot = path.string(); }
const char* ExplorerGpu::name() const { return "Xenos"; }
unsigned ExplorerGpu::drawCalls() const { waitIdle(); return p->calls; }
unsigned ExplorerGpu::triangles() const { waitIdle(); return p->tris; }

void ExplorerGpu::setMuzzleGlow(float intensity){p->muzzleGlow=intensity;}
void ExplorerGpu::warmEffect(const std::vector<unsigned>& page){p->texture(&page);}
void ExplorerGpu::warmEnemySprite(const std::vector<unsigned>& pixels,unsigned width,unsigned height){
    if(p->textures.contains(&pixels))return;
    const auto before=p->hdSprites;
    p->texture(&pixels,width,height);
    if(p->hdSprites>before)++p->enemyHd;
    else ++p->enemyOriginal;
}
void ExplorerGpu::warmHd(const std::vector<const std::vector<unsigned>*>& pages){
    auto& pack=ExplorerHdTextures::current();
    if(!pack.on())return;
    std::vector<std::pair<unsigned,const std::vector<unsigned>*>> order;
    for(auto page:pages)if(auto offset=pack.offset(page))order.emplace_back(offset,page);
    std::sort(order.begin(),order.end());
    for(auto [offset,page]:order){
        if(p->hdBytes>=(32u<<20))break;
        p->texture(page);
    }
}
void ExplorerGpu::invalidate() {
    waitIdle();
    {
        std::lock_guard lock(p->spriteReadLock);
        ++p->spriteGeneration;
        p->spriteReads.clear();
        p->spriteReady.clear();
    }
    if(p->spriteUpgraded){
        char text[96];
        std::snprintf(text,sizeof text,"HD02: sprites uploaded off the read path=%u",p->spriteUpgraded);
        plat_log(text);
        p->spriteUpgraded=0;
    }
    if(p->hdBytes||p->hdUnmatched||p->hdLimited||p->hdFailed){
        char stats[192];
        std::snprintf(stats,sizeof stats,"HD02: %u pages %u sprites %u KB, page fallback unmatched=%u budget=%u read_or_upload=%u",
                      p->hdPages,p->hdSprites,p->hdBytes/1024,p->hdUnmatched,p->hdLimited,p->hdFailed);
        plat_log(stats);
    }
    p->hdBytes=p->hdPages=p->hdSprites=0;
    p->hdUnmatched=p->hdLimited=p->hdFailed=0;
    if(p->enemyHd||p->enemyOriginal){
        char stats[100];
        std::snprintf(stats,sizeof stats,"HD02: enemy frames HD=%u original=%u",p->enemyHd,p->enemyOriginal);
        plat_log(stats);
        p->enemyHd=p->enemyOriginal=0;
    }
    p->job.batches.clear();
    p->job.batches1.clear(); p->batches1.clear();
    p->lanes[0] = p->lanes[1] = {};
    for (auto& [key, t] : p->textures) release(t);
    p->textures.clear();
    for (auto& [key, t] : p->hudTextures) release(t);
    p->hudTextures.clear();
    for (auto& image : p->images) for (auto& t : image.texture) release(t);
    p->batches.clear();
}

HDC ExplorerGpu::begin(unsigned w, unsigned h, unsigned uiWidth, unsigned uiHeight) {
    auto& r = *p;
    r.applySpriteRead();
    X.beginAt = plat_ticks_us();
    r.targetWidth = w; r.targetHeight = h;
    w = uiWidth ? uiWidth : w; h = uiHeight ? uiHeight : h;
    if (w != r.width || h != r.height || !r.dc) {
        Impl::releaseDib(r);
        r.width = w; r.height = h;
        BITMAPINFO info{};
        info.bmiHeader.biSize = sizeof(BITMAPINFOHEADER);
        info.bmiHeader.biWidth = int(w); info.bmiHeader.biHeight = -int(h);
        info.bmiHeader.biPlanes = 1; info.bmiHeader.biBitCount = 32;
        r.dc = CreateCompatibleDC(nullptr);
        r.bitmap = CreateDIBSection(r.dc, &info, DIB_RGB_COLORS, reinterpret_cast<void**>(&r.pixels), nullptr, 0);
        r.oldBitmap = SelectObject(r.dc, r.bitmap);
    }
    std::memset(r.pixels, 0, size_t(w) * h * 4);
    for (auto& [key, batch] : r.batches) batch.vertices.clear();
    r.transparent.clear(); r.imageDraws.clear(); r.hudSprites.clear();
    r.lanes[0] = r.lanes[1] = {};
    for (auto& [key, batch] : r.batches1) batch.vertices.clear();
    return r.dc;
}

void ExplorerGpu::opaqueFan(const std::vector<unsigned>* texture, const ExplorerGpuVertex* v, unsigned count, bool fog) {
    opaqueFan(texture, v, count, fog, 0);
}
void ExplorerGpu::opaqueFan(const std::vector<unsigned>* texture, const ExplorerGpuVertex* v, unsigned count, bool fog, unsigned lane) {
    // Faces come in runs of one page: skip the two map lookups for the same one again.
    auto& at = p->lanes[lane & 1];
    if (texture != at.lastTexture || fog != at.lastFog || !at.lastBatch) {
        Texture t;
        { std::lock_guard lock(p->textureLock); t = p->texture(texture); }
        auto& batches = (lane & 1) ? p->batches1 : p->batches;
        auto& b = batches[{texture, unsigned(!fog)}];
        b.texture = t; b.fog = fog; b.additive = false;
        at.lastBatch = &b; at.lastTexture = texture; at.lastFog = fog;
    }
    auto& out = at.lastBatch->vertices;
    for (unsigned i = 1; i + 1 < count; ++i) { out.push_back(v[0]); out.push_back(v[i]); out.push_back(v[i + 1]); }
}
void ExplorerGpu::triangle(const std::vector<unsigned>* texture, const std::array<ExplorerGpuVertex, 3>& v, bool fog, bool additive, bool translucent) {
    const Texture t = p->texture(texture);
    if (translucent || additive) { p->transparent.push_back({t, v, fog, additive, (v[0].z + v[1].z + v[2].z) / 3}); return; }
    auto& out = p->batch(texture, t, fog, false).vertices;
    out.insert(out.end(), v.begin(), v.end());
}
void ExplorerGpu::sprite(const std::vector<unsigned>& data, unsigned w, unsigned h, float left, float top, float scale, float z,
                         bool flipped, float roll, float originX, float originY) {
    const bool fresh=!p->textures.contains(&data);
    const unsigned previous=p->hdSprites;
    const auto uploadStart=fresh?plat_ticks_us():0;
    if(fresh&&p->spriteStreaming&&p->spriteThread&&ExplorerHdTextures::current().on()){
        p->requestSprite(data,w,h);
        p->textures.emplace(&data,p->convert(data,w,h,false,false));
    }
    const Texture tex=p->texture(&data,w,h);
    if(fresh&&plat_ticks_us()-uploadStart>5000){
        char timing[112];
        std::snprintf(timing,sizeof timing,"sprite: upload %ux%u hd=%u us=%u",w,h,
            unsigned(p->hdSprites>previous),unsigned(plat_ticks_us()-uploadStart));
        plat_log_deferred(timing);
    }
    if(fresh&&ExplorerHdTextures::current().on()){
        if(p->hdSprites>previous)++p->enemyHd;
        else ++p->enemyOriginal;
    }
    auto& out = p->batch(&data, tex, true, false).vertices;
    const float cr = std::cos(roll), sr = std::sin(roll);
    static const float corners[6][2] = {{0, 0}, {1, 0}, {1, 1}, {0, 0}, {1, 1}, {0, 1}};
    for (const auto& c : corners) {
        float x = left + c[0] * w * scale, y = top + c[1] * h * scale;
        if (roll != 0.0f) {
            const float lx = x - originX, ly = y - originY;
            x = originX + (lx * cr + ly * sr); y = originY + (-lx * sr + ly * cr);
        }
        out.push_back({x, y, z, flipped ? 1 - c[0] : c[0], c[1], 1, 1, 1, 1});
    }
}
void ExplorerGpu::hudSprite(const std::vector<unsigned>& pixels, unsigned w, unsigned h, float left, float top, float scale) {
    drawHudSprite(pixels,w,h,left,top,scale,false);
}
void ExplorerGpu::drawHudSprite(const std::vector<unsigned>& pixels,unsigned w,unsigned h,float left,float top,float scale,bool attachment){
    // Known by content: a weapon change frees the old frames and new ones can take the same memory.
    uint64_t hash = 0xcbf29ce484222325ull;
    for (auto v : pixels) hash = (hash ^ v) * 0x100000001b3ull;
    const std::array<uint64_t, 2> key{hash, (uint64_t(w) << 32) | h | (uint64_t(attachment)<<63)};
    auto found = p->hudTextures.find(key);
    if (found == p->hudTextures.end()){
        unsigned before=p->hdSprites;
        found=p->hudTextures.emplace(key,p->convert(pixels,w,h,attachment)).first;
        if(p->hdSprites>before)plat_log(attachment?"HD02: attachment pack":"HD02: HUD");
    }
    HudSprite s{found->second, {}};
    static const float corners[6][2] = {{0, 0}, {1, 0}, {1, 1}, {0, 0}, {1, 1}, {0, 1}};
    for (unsigned i = 0; i < 6; ++i)
        s.vertices[i] = {left + corners[i][0] * w * scale, top + corners[i][1] * h * scale, 32, corners[i][0], corners[i][1], 1, 1, 1, 1};
    p->hudSprites.push_back(s);
}
void ExplorerGpu::warmAttachment(const std::vector<unsigned>& pixels,unsigned width,unsigned height){
    drawHudSprite(pixels,width,height,0,0,1,true);
    p->hudSprites.pop_back();
}
bool ExplorerGpu::warmAttachmentRemaster(const std::filesystem::path& root){
    if(p->attachmentRemasterChecked)return p->attachmentHd.front().ok;
    p->attachmentRemasterChecked=true;
    auto* file=std::fopen((root/"facehugger360.bin").string().c_str(),"rb");
    if(!file)return false;
    constexpr unsigned width=1008,height=768;
    constexpr size_t pixels=size_t(width)*height;
    unsigned header[2]{};
    bool ok=std::fread(header,sizeof(header),1,file)==1&&header[0]==0x46484731&&
        header[1]==(width<<16|height)&&!std::fseek(file,0,SEEK_END)&&
        std::ftell(file)==long(sizeof(header)+pixels*4*4)&&!std::fseek(file,sizeof(header),SEEK_SET);
    if(ok){
        waitIdle();
        std::vector<unsigned> buffer(pixels);
        for(auto& texture:p->attachmentHd){
            if(std::fread(buffer.data(),sizeof(unsigned),pixels,file)!=pixels){ok=false;break;}
            texture=makeTexture(width,height,true);
            if(!texture.ok){ok=false;break;}
            xsdk_texture_upload(&texture.tex,0,buffer.data(),width*4);
        }
    }
    std::fclose(file);
    if(!ok){
        for(auto& texture:p->attachmentHd)release(texture);
        plat_log("FHG1: invalid or unavailable textures");
        return false;
    }
    for(const auto& texture:p->attachmentHd)p->stale.push_back(texture.tex);
    plat_log("FHG1: 4 remastered frames ready");
    return true;
}
bool ExplorerGpu::attachmentRemaster(int frame,float left,float top,float scale){
    if(frame<0||frame>=int(p->attachmentHd.size())||!p->attachmentHd[frame].ok)return false;
    HudSprite sprite{p->attachmentHd[frame],{}};
    sprite.smooth=true;
    static constexpr float corners[6][2]={{0,0},{1,0},{1,1},{0,0},{1,1},{0,1}};
    for(unsigned i=0;i<6;++i){
        const auto u=corners[i][0],v=corners[i][1];
        sprite.vertices[i]={left+u*126*scale,top+v*96*scale,32,u,v,1,1,1,1};
    }
    p->hudSprites.push_back(sprite);
    const auto before=p->attachmentRemasterSeen;
    p->attachmentRemasterSeen|=1u<<frame;
    if(before!=15&&p->attachmentRemasterSeen==15)plat_log_deferred("FHG1: all 4 frames drawn");
    return true;
}
unsigned* ExplorerGpu::uiPixels() { return p->pixels; }
void ExplorerGpu::attachmentSprite(const std::vector<unsigned>& pixels,unsigned w,unsigned h,float left,float top,float scale){
    drawHudSprite(pixels,w,h,left,top,scale,true);
    p->hudSprites.back().smooth=ExplorerHdTextures::current().on();
}
void ExplorerGpu::hudImage(unsigned slot, const std::vector<unsigned>& pixels, unsigned w, unsigned h, unsigned u0, unsigned u1,
                           float left, float top, float scale) {
    if (slot >= p->images.size() || !w || !h || u1 <= u0 || pixels.size() < size_t(w) * h) return;
    ImageDraw d{slot, pixels.data(), w, h, {}, {}};
    static const float corners[6][2] = {{0, 0}, {1, 0}, {1, 1}, {0, 0}, {1, 1}, {0, 1}};
    for (unsigned i = 0; i < 6; ++i)
        d.vertices[i] = {left + corners[i][0] * float(u1 - u0) * scale, top + corners[i][1] * float(h) * scale, 32,
                         (corners[i][0] != 0 ? float(u1) : float(u0)) / float(w), corners[i][1], 1, 1, 1, 1};
    p->imageDraws.push_back(d);
}
void ExplorerGpu::hudLayer(const unsigned* pixels, unsigned w, unsigned h, unsigned alpha) {
    p->hudPixels.assign(pixels, pixels + size_t(w) * h);
    for (auto& pixel : p->hudPixels) if ((pixel & 0xffffff) && (pixel >> 24) < 0x80) pixel |= 0xff000000u;
    p->hudWidth = w; p->hudHeight = h; p->hudAlpha = std::min(alpha, 255u) / 255.f;
}

void ExplorerGpu::finish(bool opaque, unsigned brightness) {
    auto& r = *p;
    if (!X.open || !r.width) return;
    if (X.beginAt) X.drawTime += plat_ticks_us() - X.beginAt;
    plat_prof(ProfSubmit);
    // The pictures of the HUD change with the next frame's logic: the render thread gets its own copies.
    const unsigned* previousSource=nullptr;
    const ImageDraw* previousImage=nullptr;
    for(auto& d:r.imageDraws){
        const auto* source=d.pixels;
        if(previousImage&&source==previousSource&&d.slot==previousImage->slot&&
           d.w==previousImage->w&&d.h==previousImage->h){
            d.pixels=previousImage->pixels;
        }else{
            d.copy.assign(source,source+size_t(d.w)*d.h);
            d.pixels=d.copy.data();
        }
        previousSource=source;
        previousImage=&d;
    }
    // Copiar enquanto a thread de render ainda apresenta o quadro anterior.
    plat_prof(ProfRenderWait);
    waitIdle();
    plat_prof(ProfSubmit);
    X.calls += r.calls; X.tris += r.tris;
    const auto total=[](const RenderProfile& a){return a.preparation+a.encode+a.present;};
    if(total(lastRender)>total(slowRender))slowRender=lastRender;
    if(X.frames&&X.frames%300==0&&slowRender.frame){
        char report[220];
        std::snprintf(report,sizeof report,"render pior %u: preparar %.2f (fence %.2f), comandos %.2f, apresentar %.2f (buffer %.2f, resolve %.2f, flip %.2f) ms",
            slowRender.frame,slowRender.preparation/1000.,slowRender.fence/1000.,slowRender.encode/1000.,slowRender.present/1000.,slowRender.bufferWait/1000.,slowRender.resolve/1000.,slowRender.flip/1000.);
        plat_log_deferred(report);
        slowRender={};
    }
    perf();
    // No vídeo filtrado a interface fica sobre o filme e precisa de transparência.
    r.opaque = opaque && (r.imageDraws.empty() || r.imageDraws.front().slot != 8);
    r.fade = brightness;
    std::swap(static_cast<Scene&>(r), r.job);
    r.filtering = r.job.filtering; r.brightness = r.job.brightness; r.fogScale = r.job.fogScale;
    r.grade = r.job.grade; r.gradeCurve = r.job.gradeCurve; r.gradeDirty = false;
    X.drawing = X.building++;
    gImpl = p.get();
    gSubmit = [](void* impl) { static_cast<Impl*>(impl)->submit(); };
    gGpuPresented = true;
    X.busy = true;
    r.job.smoothEffects=ExplorerHdTextures::current().on();
    NtSetEvent(X.go, nullptr);
    plat_prof(ProfLogic);
    plat_prof_frame();
}

void ExplorerGpu::Impl::submit() {
    const auto started=plat_ticks_us();
    auto& r = *this;
    Scene& f = job;
    calls = tris = 0;
    for (const auto& texture : f.stale) xsdk_gpu_invalidate(texture.address, texture.size_bytes);
    f.stale.clear();
    if (f.gradeDirty) {
        release(X.grade);
        X.grade = makeTexture(256, 1, false);
        std::array<unsigned, 256> texels{};
        for (unsigned i = 0; i < 256; ++i) texels[i] = 0xff000000u | f.gradeCurve[i] * 0x010101u;
        upload(X.grade, texels.data(), 1024);
        f.gradeDirty = false;
    }
    beginDraw(f.brightness==1.f&&!f.grade);
    X.finishStart = plat_ticks_us();
    const auto fit = explorerFit(ScreenW, ScreenH, f.targetWidth, f.targetHeight);
    xsdk_gpu_set_viewport(float(fit.x), float(fit.y), float(fit.width), float(fit.height), 0.f, 1.f);
    xsdk_gpu_set_scissor(fit.x, fit.y, fit.width, fit.height);
    const XsdkSamplerState& world = f.filtering ? X.linear : X.point;

    xsdk_gpu_set_depth_stencil(&X.depthWrite);
    xsdk_gpu_set_blend(&X.blendOff);
    int fogState=-1;
    auto setWorldFog=[&](bool fog){
        if(fogState==int(fog))return;
        constants(r.state(true,fog));
        fogState=int(fog);
    };
    auto drawBatch = [&](const Batch& batch) {
        if(batch.vertices.empty())return;
        setWorldFog(batch.fog);
        r.draw(batch.texture, batch.vertices.data(), unsigned(batch.vertices.size()), world);
    };
    // Per page, the first core's faces then the second's: the order one core would have drawn them in.
    for (auto& [key, batch] : f.batches) {
        drawBatch(batch);
        if (auto other = f.batches1.find(key); other != f.batches1.end()) drawBatch(other->second);
    }
    for (auto& [key, batch] : f.batches1) if (!f.batches.count(key)) drawBatch(batch);
    std::stable_sort(f.transparent.begin(), f.transparent.end(), [](const auto& a, const auto& b) { return a.depth > b.depth; });
    xsdk_gpu_set_depth_stencil(&X.depthTest);
    std::vector<ExplorerGpuVertex> run;
    int additiveState=-1;
    for (size_t i = 0; i < f.transparent.size();) {
        const auto& first = f.transparent[i];
        run.clear();
        for (; i < f.transparent.size(); ++i) {
            const auto& t = f.transparent[i];
            if (t.texture.offset != first.texture.offset || t.fog != first.fog || t.additive != first.additive) break;
            run.insert(run.end(), t.vertices.begin(), t.vertices.end());
        }
        if(additiveState!=int(first.additive)){
            xsdk_gpu_set_blend(first.additive ? &X.blendAdd : &X.blendAlpha);
            additiveState=int(first.additive);
        }
        setWorldFog(first.fog);
        r.draw(first.texture, run.data(), unsigned(run.size()), first.additive&&f.smoothEffects?X.linear:world);
    }

    // Everything from here is drawn over the world, without depth.
    xsdk_gpu_set_depth_stencil(&X.depthNone);
    xsdk_gpu_set_blend(&X.blendOver);
    constants(r.state(false, false));
    const float w = float(f.width), h = float(f.height);
    // Mascara monocromatica na resolucao de saida. Aplicar antes da interface.
    if (f.crt) {
        const unsigned rows=unsigned(fit.height);
        if (!r.crtMask.ok || r.crtHeight!=rows) {
            release(r.crtMask);
            r.crtHeight=rows;
            std::vector<unsigned> mask(8*rows);
            for (unsigned y=0;y<rows;++y) {
                const float phase=(y+.5f)*240.f/rows;
                const unsigned level=unsigned(242.f-13.f*std::cos(6.2831853f*phase));
                std::fill_n(mask.data()+8*y,8,0xff000000u|level*0x010101u);
            }
            r.crtMask=makeTexture(8,rows,false);
            if(r.crtMask.ok)upload(r.crtMask,mask.data(),32);
        }
        if(r.crtMask.ok){
            xsdk_gpu_set_blend(&X.blendMultiply);
            bind(r.crtMask,X.point);
            quad(0,0,w,h,1,1,1,1,1,1);
            xsdk_gpu_set_blend(&X.blendOver);
        }
        f.crt=false;
    }
    if (f.muzzleGlow>0) {
        // Halo radial aditivo em torno do clarão. Sem ler o framebuffer.
        std::array<ExplorerGpuVertex,36> halo{};
        const float x=w*.52f,y=h*.70f,radius=h*.26f,a=f.muzzleGlow*.22f;
        for(unsigned i=0;i<12;++i){
            halo[3*i]={x,y,32,.5f,.5f,a,a*.64f,a*.27f,1};
            for(unsigned j=0;j<2;++j){
                const float angle=(i+j)*6.2831853f/12;
                halo[3*i+1+j]={x+radius*std::cos(angle),y+radius*std::sin(angle),32,.5f,.5f,0,0,0,1};
            }
        }
        xsdk_gpu_set_blend(&X.blendAdd);
        r.draw(X.white,halo.data(),unsigned(halo.size()),X.point);
        xsdk_gpu_set_blend(&X.blendOver);
        f.muzzleGlow=0;
    }
    if (f.flash > 0) {                       // the damage flash: a red vignette under the HUD
        const float cx = w * .5f, cy = h * .5f, reach = cx * cx + cy * cy;
        constexpr int columns = 32, rows = 20;
        std::vector<ExplorerGpuVertex> v;
        auto at = [&](int i, int j) {
            const float x = w * float(i) / columns, y = h * float(j) / rows, edge = ((x - cx) * (x - cx) + (y - cy) * (y - cy)) / reach;
            const float a = std::min(1.f, f.flash * (.10f + .32f * edge));
            return ExplorerGpuVertex{x, y, 32, .5f, .5f, a * 180.f / 255.f, 0, 0, a};
        };
        static const int cell[6][2] = {{0, 0}, {1, 0}, {1, 1}, {0, 0}, {1, 1}, {0, 1}};
        for (int j = 0; j < rows; ++j) for (int i = 0; i < columns; ++i) for (const auto& c : cell) v.push_back(at(i + c[0], j + c[1]));
        r.draw(X.white, v.data(), unsigned(v.size()), X.point);
        f.flash = 0;
    }
    const ImageDraw* previousImage=nullptr;
    for(const auto& d:f.imageDraws){
        const bool reuse=previousImage&&previousImage->pixels==d.pixels&&previousImage->slot==d.slot;
        r.drawImage(d,reuse);
        previousImage=&d;
    }
    f.imageDraws.clear();
    for (auto& s : f.hudSprites) r.draw(s.texture, s.vertices.data(), 6, s.smooth?X.linear:X.point);
    f.hudSprites.clear();

    uploadLayer(X.overlay[X.slot], X.overlayRows[X.slot], f.pixels, f.width, f.height, f.opaque);
    bind(X.overlay[X.slot], X.point);
    quad(0, 0, w, h, 1, 1, 1, 1, 1, 1);
    ++r.calls;

    if (f.hudAlpha > 0 && f.hudWidth == f.width && f.hudHeight == f.height) {   // HUD opacity: its own layer, faded
        Texture& layer = X.layer[X.slot];
        if (!layer.ok || layer.tex.width != f.width || layer.tex.height != f.height) { release(layer); layer = makeTexture(f.width, f.height, false); }
        if (layer.ok) {
            upload(layer, f.hudPixels.data(), f.width * 4);
            bind(layer, X.point);
            quad(0, 0, w, h, 1, 1, f.hudAlpha, f.hudAlpha, f.hudAlpha, f.hudAlpha);
        }
    }
    f.hudAlpha = 0;
    if (f.fade < 255) {                  // whole-frame fade
        const float factor = f.fade / 255.f;
        xsdk_gpu_set_blend(&X.blendMultiply);
        bind(X.white, X.point);
        quad(0, 0, w, h, 1, 1, factor, factor, factor, 1);
    }
    const auto encoded=plat_ticks_us();
    lastRender={X.frames+1,X.finishStart-started,encoded-X.finishStart,0,lastFenceWait};
    endDraw(f.shot);
}
