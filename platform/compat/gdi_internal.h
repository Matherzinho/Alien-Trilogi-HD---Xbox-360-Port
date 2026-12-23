#pragma once
#include <cstdint>
#include <vector>
#include "windows.h"
struct WinObject {
    enum Type { Brush, Pen, Font, Bitmap, Stock } type;
    int selected = 0; bool doomed = false;          // as GDI: an object a DC holds outlives DeleteObject
    std::uint32_t color = 0; bool hollow = false; int width = 1;        // brush/pen; width also pen width
    int height = 16;                                                     // font
    int w = 0, h = 0; std::uint32_t* pixels = nullptr; std::vector<std::uint32_t> own;   // bitmap, top row first
};
struct WinDC {
    WinObject *bitmap = nullptr, *brush = nullptr, *pen = nullptr, *font = nullptr;
    std::uint32_t textColor = 0, bkColor = 0xffffff; int bkMode = 2, x = 0, y = 0;
    bool screen = false;
    bool clipped = false; RECT clip{0, 0, 0, 0};
    struct Saved { WinObject *bitmap, *brush, *pen, *font; std::uint32_t textColor, bkColor; int bkMode, x, y; bool clipped; RECT clip; };
    std::vector<Saved> saved;
    std::vector<WinObject*> doomed;     // deleted while selected: the old handle may still be selected back
};
struct WinWindow { WNDPROC proc = nullptr; LONG_PTR user = 0, style = 0, exStyle = 0; int width = 1280, height = 720; bool dirty = true; };
extern WinDC gScreenDC;            // the window's surface
void gdiResizeScreen(int width, int height);
