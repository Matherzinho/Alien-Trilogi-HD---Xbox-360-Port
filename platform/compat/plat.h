// What each platform (Xbox 360, Linux headless test) provides under the Windows layer.
#pragma once
#include <cstdint>
#include "windows.h"
void plat_init();
std::uint64_t plat_ticks_us();
void plat_sleep_ms(unsigned);
const char* plat_root();                                   // folder that holds GameData, ending without a slash
void plat_present(const std::uint32_t* pixels, int width, int height);   // 0x00RRGGBB, top row first
int plat_run_game();                                       // WinMain (win.cpp)
bool plat_pump(HWND window);                               // feed input messages; false to quit
void plat_log(const char* text);
void plat_log_memory(const char* when);             // free physical memory and heap in use
// Controller 1, with the button numbers of SDL_GamepadButton (the bindings the game saves).
struct PlatPad { bool connected = false; std::uint32_t buttons = 0; bool leftTrigger = false, rightTrigger = false; short lx = 0, ly = 0, rx = 0, ry = 0; };
PlatPad plat_pad();                        // axes as SDL: down and right positive
void plat_rumble(float low, float high, unsigned ms);
// Audio: `fill` is called from the platform's mixer thread for 48 kHz stereo native-endian 16-bit frames.
bool plat_audio_start(void (*fill)(void* context, short* out, unsigned frames), void* context);
void plat_audio_stop();

// Runs fn(context, 0) here and fn(context, 1) on a worker on another core; returns when both are done.
void plat_parallel(void (*fn)(void* context, unsigned lane), void* context, unsigned lanes = 2);
// Frame profile: time since the last mark is charged to the section it named. Reported with the "perf:" line.
enum PlatSection { ProfLogic, ProfSetup, ProfGeometry, ProfFaces, ProfSprites, ProfHud, ProfSubmit, ProfPresent, ProfRules, ProfPickups, ProfEnemies, ProfRenderWait, ProfCount };
#ifdef _XBOX_PROFILE
void plat_prof(PlatSection section);
#else
inline void plat_prof(PlatSection) {}
#endif
