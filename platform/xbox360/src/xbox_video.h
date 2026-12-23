// The Xenos side of the port: the GPU renderer (ExplorerGpu) and the present used by the software path.
#pragma once
#include <cstdint>
bool xv_open();                                                               // false: no usable GPU
void xv_present_software(const std::uint32_t* pixels, int width, int height); // 0x00RRGGBB, top row first
unsigned xv_frames();                                                         // frames presented so far
