// The GDI calls of the host code, drawing into 32-bit memory bitmaps (0x00RRGGBB, like a Windows DIB).
#include <algorithm>
#include <vector>
#include <cmath>
#include <cstdlib>
#include "gdi_internal.h"
#include "font8x16.h"

WinDC gScreenDC;
namespace {
std::uint32_t px(COLORREF c) { return (std::uint32_t(c & 255) << 16) | (c & 0xff00) | ((c >> 16) & 255); }
WinObject* stockBitmap() { static WinObject o; static std::uint32_t one; o.type = WinObject::Bitmap; o.w = o.h = 1; o.pixels = &one; return &o; }
struct Surface { std::uint32_t* p; int w, h; int x0, y0, x1, y1; };      // x0..y1: the DC's clip rectangle
bool surface(HDC dc, Surface& s) {
    if (!dc || !dc->bitmap || !dc->bitmap->pixels) return false;
    s = {dc->bitmap->pixels, dc->bitmap->w, dc->bitmap->h, 0, 0, dc->bitmap->w, dc->bitmap->h};
    if (dc->clipped) { s.x0 = std::max(s.x0, int(dc->clip.left)); s.y0 = std::max(s.y0, int(dc->clip.top)); s.x1 = std::min(s.x1, int(dc->clip.right)); s.y1 = std::min(s.y1, int(dc->clip.bottom)); }
    return true;
}
void span(const Surface& s, int x0, int x1, int y, std::uint32_t c) {
    if (y < s.y0 || y >= s.y1) return;
    x0 = std::max(x0, s.x0); x1 = std::min(x1, s.x1);
    if (x0 < x1) std::fill(s.p + size_t(y) * s.w + x0, s.p + size_t(y) * s.w + x1, c);
}
void plot(const Surface& s, int x, int y, std::uint32_t c, int width) {
    if (width <= 1) { if (x >= s.x0 && y >= s.y0 && x < s.x1 && y < s.y1) s.p[size_t(y) * s.w + x] = c; return; }
    for (int j = -(width / 2); j < width - width / 2; ++j) span(s, x - width / 2, x - width / 2 + width, y + j, c);
}
void line(const Surface& s, int x0, int y0, int x1, int y1, std::uint32_t c, int width) {
    const int limit = 1 << 15;
    x0 = std::clamp(x0, -limit, limit); x1 = std::clamp(x1, -limit, limit); y0 = std::clamp(y0, -limit, limit); y1 = std::clamp(y1, -limit, limit);
    int dx = std::abs(x1 - x0), dy = -std::abs(y1 - y0), sx = x0 < x1 ? 1 : -1, sy = y0 < y1 ? 1 : -1, error = dx + dy;
    while (x0 != x1 || y0 != y1) {                  // GDI leaves the end point out
        plot(s, x0, y0, c, width);
        const int twice = 2 * error;
        if (twice >= dy) { error += dy; x0 += sx; }
        if (twice <= dx) { error += dx; y0 += sy; }
    }
}
// One source pixel rectangle copied (scaled, nearest) onto a destination rectangle.
template<class Fetch, class Put>
void scale(const Surface& d, int dx, int dy, int dw, int dh, int sx, int sy, int sw, int sh, Fetch fetch, Put put) {
    if (!dw || !dh || !sw || !sh) return;
    const int ax = std::abs(dw), ay = std::abs(dh);
    const int left = dw < 0 ? dx + dw : dx, top = dh < 0 ? dy + dh : dy;
    const int x0 = std::max(0, d.x0 - left), x1 = std::min(ax, d.x1 - left);
    if (x0 >= x1) return;
    // The source column of each destination column, worked out once: a 64-bit division per pixel costs the console
    // more than the copy itself.
    static std::vector<int> columns;
    columns.resize(size_t(x1));
    for (int x = x0; x < x1; ++x) columns[x] = sx + unsigned(dw < 0 ? ax - 1 - x : x) * unsigned(std::abs(sw)) / unsigned(ax) * (sw < 0 ? -1 : 1);
    for (int y = std::max(0, d.y0 - top); y < ay && top + y < d.y1; ++y) {
        const int v = sy + int(unsigned(dh < 0 ? ay - 1 - y : y) * unsigned(std::abs(sh)) / unsigned(ay)) * (sh < 0 ? -1 : 1);
        std::uint32_t* out = d.p + size_t(top + y) * d.w + left;
        for (int x = x0; x < x1; ++x) put(out[x], fetch(columns[x], v));
    }
}
// AlphaBlend of a source drawn over per-pixel alpha at its own size: the HUD, once a frame over the whole view.
void overlayAt(const Surface& d, const Surface& s, int dx, int dy, int w, int h, int sx, int sy) {
    const int x0 = std::max({0, d.x0 - dx, -sx}), x1 = std::min({w, d.x1 - dx, s.w - sx});
    const int y0 = std::max({0, d.y0 - dy, -sy}), y1 = std::min({h, d.y1 - dy, s.h - sy});
    for (int y = y0; y < y1; ++y) {
        const std::uint32_t* in = s.p + size_t(sy + y) * s.w + sx;
        std::uint32_t* out = d.p + size_t(dy + y) * d.w + dx;
        for (int x = x0; x < x1; ++x) {
            const std::uint32_t c = in[x];
            if (!c) continue;
            const unsigned alpha = c >> 24;
            if (alpha == 255) { out[x] = c & 0xffffffu; continue; }
            const std::uint32_t under = out[x];
            unsigned r = ((c >> 16) & 255) + ((under >> 16) & 255) * (255 - alpha) / 255;
            unsigned g = ((c >> 8) & 255) + ((under >> 8) & 255) * (255 - alpha) / 255;
            unsigned b = (c & 255) + (under & 255) * (255 - alpha) / 255;
            out[x] = std::min(r, 255u) << 16 | std::min(g, 255u) << 8 | std::min(b, 255u);
        }
    }
}
const unsigned char* glyph(unsigned code) {
    for (auto& g : kFont) if (g.code == code) return g.rows;
    return kFont['?' - 32].rows;
}
int cell(HDC dc) { return std::max(8, dc && dc->font ? std::abs(dc->font->height) : 16); }
void drawText(HDC dc, int x, int y, const wchar_t* text, int count) {
    Surface s; if (!surface(dc, s)) return;
    const int h = cell(dc), w = std::max(4, h / 2);
    for (int i = 0; i < count; ++i, x += w) {
        if (dc->bkMode == OPAQUE) for (int j = 0; j < h; ++j) span(s, x, x + w, y + j, dc->bkColor);
        const unsigned char* rows = glyph(unsigned(text[i]));
        for (int j = 0; j < h; ++j) {
            const unsigned char bits = rows[j * 16 / h];
            for (int k = 0; k < w; ++k) if (bits & (1 << (k * 8 / w))) plot(s, x + k, y + j, dc->textColor, 1);
        }
    }
}
WinObject* make(WinObject::Type type) { auto* o = new WinObject; o->type = type; return o; }
}

// Keeps a deleted object alive after it is deselected (a program may restore it), a few per DC.
void deselect(HDC dc, WinObject* o) {
    if (!o || o->selected <= 0 || --o->selected != 0 || !o->doomed) return;
    if (std::find(dc->doomed.begin(), dc->doomed.end(), o) != dc->doomed.end()) return;
    dc->doomed.push_back(o);
    if (dc->doomed.size() <= 32) return;
    for (auto it = dc->doomed.begin(); it != dc->doomed.end(); ++it) if ((*it)->selected == 0) { delete *it; dc->doomed.erase(it); break; }
}

void gdiResizeScreen(int width, int height) {
    static WinObject screen;
    screen.type = WinObject::Bitmap; screen.w = width; screen.h = height;
    screen.own.assign(size_t(width) * height, 0); screen.pixels = screen.own.data();
    gScreenDC.bitmap = &screen; gScreenDC.screen = true;
}

HDC CreateCompatibleDC(HDC) { auto* dc = new WinDC; dc->bitmap = stockBitmap(); return dc; }
BOOL DeleteDC(HDC dc) {
    if (!dc || dc == &gScreenDC) return TRUE;
    for (WinObject* o : {dc->bitmap, dc->brush, dc->pen, dc->font}) deselect(dc, o);
    for (WinObject* o : dc->doomed) if (o->selected == 0) delete o;
    delete dc;
    return TRUE;
}
HDC GetDC(HWND) { if (!gScreenDC.bitmap) gdiResizeScreen(1280, 720); return &gScreenDC; }
int ReleaseDC(HWND, HDC) { return 1; }

HBITMAP CreateCompatibleBitmap(HDC, int w, int h) {
    auto* o = make(WinObject::Bitmap); o->w = std::max(1, w); o->h = std::max(1, h);
    o->own.assign(size_t(o->w) * o->h, 0); o->pixels = o->own.data(); return o;
}
HBITMAP CreateDIBSection(HDC dc, const BITMAPINFO* info, UINT, void** bits, HANDLE, DWORD) {
    auto* o = CreateCompatibleBitmap(dc, info->bmiHeader.biWidth, std::abs(info->bmiHeader.biHeight));
    if (bits) *bits = o->pixels;
    return o;
}
HBITMAP CreateBitmap(int w, int h, UINT, UINT, const void* bits) {
    auto* o = CreateCompatibleBitmap(nullptr, w, h);
    if (bits) std::memcpy(o->pixels, bits, size_t(w) * h * 4);
    return o;
}
HBRUSH CreateSolidBrush(COLORREF c) { auto* o = make(WinObject::Brush); o->color = px(c); return o; }
HPEN CreatePen(int, int width, COLORREF c) { auto* o = make(WinObject::Pen); o->color = px(c); o->width = std::max(1, width); return o; }
HFONT CreateFontW(int height, int, int, int, int, DWORD, DWORD, DWORD, DWORD, DWORD, DWORD, DWORD, DWORD, LPCWSTR) {
    auto* o = make(WinObject::Font); o->height = height ? std::abs(height) : 16; return o;
}
HGDIOBJ GetStockObject(int id) {
    static WinObject black, white, hollow, nullPen, font;
    black.type = white.type = hollow.type = nullPen.type = font.type = WinObject::Stock;
    white.color = 0xffffff; hollow.hollow = nullPen.hollow = true;
    switch (id) {
        case BLACK_BRUSH: return &black; case WHITE_BRUSH: return &white; case NULL_BRUSH: return &hollow;
        case NULL_PEN: return &nullPen; default: return &font;
    }
}
HGDIOBJ SelectObject(HDC dc, HGDIOBJ object) {
    if (!dc || !object) return nullptr;
    WinObject** slot = nullptr;
    if (object->type == WinObject::Brush) slot = &dc->brush;
    else if (object->type == WinObject::Pen) slot = &dc->pen;
    else if (object->type == WinObject::Font) slot = &dc->font;
    else if (object->type == WinObject::Bitmap) slot = &dc->bitmap;
    else if (object == GetStockObject(NULL_PEN)) slot = &dc->pen;
    else if (object == GetStockObject(DEFAULT_GUI_FONT)) slot = &dc->font;
    else slot = &dc->brush;
    WinObject* previous = *slot; if (*slot != object) { ++object->selected; deselect(dc, *slot); *slot = object; } return previous;
}
BOOL DeleteObject(HGDIOBJ o) {
    if (!o || o->type == WinObject::Stock || o == stockBitmap()) return TRUE;
    if (o->selected > 0) o->doomed = true; else delete o;
    return TRUE;
}

int FillRect(HDC dc, const RECT* r, HBRUSH brush) {
    Surface s; if (!surface(dc, s) || !brush || brush->hollow) return 0;
    for (long y = std::max(r->top, 0L); y < std::min<long>(r->bottom, s.h); ++y) span(s, r->left, r->right, y, brush->color);
    return 1;
}
BOOL Rectangle(HDC dc, int l, int t, int r, int b) {
    Surface s; if (!surface(dc, s)) return FALSE;
    if (dc->brush && !dc->brush->hollow) for (int y = std::max(t, 0); y < std::min(b, s.h); ++y) span(s, l, r, y, dc->brush->color);
    if (!dc->pen || !dc->pen->hollow) {
        const std::uint32_t c = dc->pen ? dc->pen->color : 0; const int w = dc->pen ? dc->pen->width : 1;
        line(s, l, t, r - 1, t, c, w); line(s, r - 1, t, r - 1, b - 1, c, w); line(s, r - 1, b - 1, l, b - 1, c, w); line(s, l, b - 1, l, t, c, w);
    }
    return TRUE;
}
BOOL Ellipse(HDC dc, int l, int t, int r, int b) {
    Surface s; if (!surface(dc, s)) return FALSE;
    const double cx = (l + r - 1) / 2.0, cy = (t + b - 1) / 2.0, rx = std::max(0.5, (r - l) / 2.0), ry = std::max(0.5, (b - t) / 2.0);
    const bool fill = dc->brush && !dc->brush->hollow, edge = !dc->pen || !dc->pen->hollow;
    for (int y = std::max(t, 0); y < std::min(b, s.h); ++y) {
        const double d = 1.0 - ((y - cy) / ry) * ((y - cy) / ry); if (d < 0) continue;
        const double half = rx * std::sqrt(d); const int x0 = int(std::lround(cx - half)), x1 = int(std::lround(cx + half));
        if (fill) span(s, x0, x1 + 1, y, dc->brush->color);
        if (edge) { const std::uint32_t c = dc->pen ? dc->pen->color : 0; plot(s, x0, y, c, 1); plot(s, x1, y, c, 1); }
    }
    return TRUE;
}
BOOL Polygon(HDC dc, const POINT* points, int count) {
    Surface s; if (!surface(dc, s) || count < 2) return FALSE;
    if (dc->brush && !dc->brush->hollow) {
        long top = points[0].y, bottom = points[0].y;
        for (int i = 1; i < count; ++i) { top = std::min(top, points[i].y); bottom = std::max(bottom, points[i].y); }
        std::vector<double> x;
        for (long y = std::max(top, 0L); y <= std::min<long>(bottom, s.h - 1); ++y) {
            x.clear();
            for (int i = 0, j = count - 1; i < count; j = i++) {
                const double ay = points[i].y, by = points[j].y, at = y + 0.5;
                if ((ay <= at && by > at) || (by <= at && ay > at)) x.push_back(points[i].x + (at - ay) * (points[j].x - points[i].x) / (by - ay));
            }
            std::sort(x.begin(), x.end());
            for (size_t i = 0; i + 1 < x.size(); i += 2) span(s, int(std::lround(x[i])), int(std::lround(x[i + 1])), y, dc->brush->color);
        }
    }
    if (!dc->pen || !dc->pen->hollow)
        for (int i = 0, j = count - 1; i < count; j = i++)
            line(s, points[j].x, points[j].y, points[i].x, points[i].y, dc->pen ? dc->pen->color : 0, dc->pen ? dc->pen->width : 1);
    return TRUE;
}
BOOL Polyline(HDC dc, const POINT* points, int count) {
    Surface s; if (!surface(dc, s)) return FALSE;
    for (int i = 0; i + 1 < count; ++i)
        line(s, points[i].x, points[i].y, points[i + 1].x, points[i + 1].y, dc->pen ? dc->pen->color : 0, dc->pen ? dc->pen->width : 1);
    return TRUE;
}
BOOL MoveToEx(HDC dc, int x, int y, POINT* old) { if (old) *old = {dc->x, dc->y}; dc->x = x; dc->y = y; return TRUE; }
BOOL LineTo(HDC dc, int x, int y) {
    Surface s;
    if (surface(dc, s) && (!dc->pen || !dc->pen->hollow))
        line(s, dc->x, dc->y, x, y, dc->pen ? dc->pen->color : 0, dc->pen ? dc->pen->width : 1);
    dc->x = x; dc->y = y; return TRUE;
}
COLORREF SetPixel(HDC dc, int x, int y, COLORREF c) { Surface s; if (surface(dc, s)) plot(s, x, y, px(c), 1); return c; }
int SetBkMode(HDC dc, int mode) { int old = dc->bkMode; dc->bkMode = mode; return old; }
COLORREF SetBkColor(HDC dc, COLORREF c) { dc->bkColor = px(c); return c; }
COLORREF SetTextColor(HDC dc, COLORREF c) { dc->textColor = px(c); return c; }
BOOL TextOutW(HDC dc, int x, int y, LPCWSTR text, int count) { drawText(dc, x, y, text, count < 0 ? int(std::wcslen(text)) : count); return TRUE; }
BOOL GetTextExtentPoint32W(HDC dc, LPCWSTR, int count, SIZE* size) { const int h = cell(dc); size->cx = std::max(4, h / 2) * count; size->cy = h; return TRUE; }
int GetTextFaceW(HDC, int, LPWSTR face) { if (face) face[0] = 0; return 0; }
int DrawTextW(HDC dc, LPCWSTR text, int count, RECT* r, UINT format) {
    const int length = count < 0 ? int(std::wcslen(text)) : count, h = cell(dc), w = std::max(4, h / 2);
    int x = r->left, y = r->top;
    if (format & DT_CENTER) x = r->left + (r->right - r->left - w * length) / 2;
    if (format & DT_RIGHT) x = r->right - w * length;
    if (format & DT_VCENTER) y = r->top + (r->bottom - r->top - h) / 2;
    if (format & DT_BOTTOM) y = r->bottom - h;
    if (!(format & DT_CALCRECT)) drawText(dc, x, y, text, length);
    return h;
}
int SetStretchBltMode(HDC, int) { return COLORONCOLOR; }

int StretchDIBits(HDC dc, int dx, int dy, int dw, int dh, int sx, int sy, int sw, int sh, const void* bits, const BITMAPINFO* info, UINT, DWORD) {
    Surface d; if (!surface(dc, d) || !bits) return 0;
    const int width = info->bmiHeader.biWidth, height = std::abs(info->bmiHeader.biHeight), depth = info->bmiHeader.biBitCount;
    const bool topDown = info->bmiHeader.biHeight < 0;
    const auto* bytes = static_cast<const unsigned char*>(bits);
    const size_t stride = (size_t(width) * depth / 8 + 3) & ~size_t(3);
    const int first = topDown ? sy : height - sy - sh;
    scale(d, dx, dy, dw, dh, sx, first, sw, sh,
        [&](int u, int v) -> std::uint32_t {
            if (u < 0 || v < 0 || u >= width || v >= height) return 0;
            const unsigned char* row = bytes + stride * size_t(topDown ? v : height - 1 - v);
            if (depth == 32) { std::uint32_t value; std::memcpy(&value, row + u * 4, 4); return value; }
            return (std::uint32_t(row[u * 3 + 2]) << 16) | (std::uint32_t(row[u * 3 + 1]) << 8) | row[u * 3];
        },
        [](std::uint32_t& out, std::uint32_t in) { out = in; });
    return height;
}
int SetDIBitsToDevice(HDC dc, int dx, int dy, DWORD w, DWORD h, int sx, int sy, UINT, UINT, const void* bits, const BITMAPINFO* info, UINT usage) {
    return StretchDIBits(dc, dx, dy, int(w), int(h), sx, sy, int(w), int(h), bits, info, usage, SRCCOPY);
}
BOOL StretchBlt(HDC dc, int dx, int dy, int dw, int dh, HDC source, int sx, int sy, int sw, int sh, DWORD) {
    Surface d, s; if (!surface(dc, d) || !surface(source, s)) return FALSE;
    scale(d, dx, dy, dw, dh, sx, sy, sw, sh,
        [&](int u, int v) { return (u < 0 || v < 0 || u >= s.w || v >= s.h) ? 0u : s.p[size_t(v) * s.w + u]; },
        [](std::uint32_t& out, std::uint32_t in) { out = in; });
    return TRUE;
}
BOOL BitBlt(HDC dc, int dx, int dy, int w, int h, HDC source, int sx, int sy, DWORD rop) {
    return StretchBlt(dc, dx, dy, w, h, source, sx, sy, w, h, rop);
}
BOOL AlphaBlend(HDC dc, int dx, int dy, int dw, int dh, HDC source, int sx, int sy, int sw, int sh, BLENDFUNCTION f) {
    Surface d, s; if (!surface(dc, d) || !surface(source, s)) return FALSE;
    const unsigned constant = f.SourceConstantAlpha; const bool perPixel = f.AlphaFormat & AC_SRC_ALPHA;
    if (perPixel && constant == 255 && dw == sw && dh == sh && dw > 0 && dh > 0) { overlayAt(d, s, dx, dy, dw, dh, sx, sy); return TRUE; }
    scale(d, dx, dy, dw, dh, sx, sy, sw, sh,
        [&](int u, int v) { return (u < 0 || v < 0 || u >= s.w || v >= s.h) ? 0u : s.p[size_t(v) * s.w + u]; },
        [&](std::uint32_t& out, std::uint32_t in) {
            const unsigned alpha = perPixel ? ((in >> 24) * constant) / 255 : constant;
            std::uint32_t result = 0;
            for (int shift = 0; shift < 24; shift += 8) {
                const unsigned over = (in >> shift) & 255, under = (out >> shift) & 255;
                const unsigned value = (perPixel ? over * constant / 255 : over * constant / 255) + under * (255 - alpha) / 255;
                result |= std::min(value, 255u) << shift;
            }
            out = result;
        });
    return TRUE;
}
int GetDIBits(HDC, HBITMAP bitmap, UINT, UINT lines, void* bits, BITMAPINFO* info, UINT) {
    if (!bitmap || !bits) return 0;
    const int height = std::min<int>(lines, bitmap->h);
    for (int y = 0; y < height; ++y) {
        const std::uint32_t* row = bitmap->pixels + size_t(info->bmiHeader.biHeight < 0 ? y : bitmap->h - 1 - y) * bitmap->w;
        std::memcpy(static_cast<std::uint32_t*>(bits) + size_t(y) * bitmap->w, row, size_t(bitmap->w) * 4);
    }
    return height;
}
LONG GetBitmapBits(HBITMAP bitmap, LONG bytes, void* out) {
    if (!bitmap) return 0;
    const LONG count = std::min<LONG>(bytes, LONG(size_t(bitmap->w) * bitmap->h * 4));
    std::memcpy(out, bitmap->pixels, count); return count;
}
BOOL GdiFlush() { return TRUE; }
int SaveDC(HDC dc) { dc->saved.push_back({dc->bitmap, dc->brush, dc->pen, dc->font, dc->textColor, dc->bkColor, dc->bkMode, dc->x, dc->y, dc->clipped, dc->clip}); return int(dc->saved.size()); }
BOOL RestoreDC(HDC dc, int level) {
    const int index = level < 0 ? int(dc->saved.size()) + level : level - 1;
    if (index < 0 || index >= int(dc->saved.size())) return FALSE;
    const auto s = dc->saved[index]; dc->saved.resize(index);
    for (WinObject* o : {s.bitmap, s.brush, s.pen, s.font}) if (o) ++o->selected;
    for (WinObject* o : {dc->bitmap, dc->brush, dc->pen, dc->font}) deselect(dc, o);
    dc->bitmap = s.bitmap; dc->brush = s.brush; dc->pen = s.pen; dc->font = s.font; dc->textColor = s.textColor; dc->bkColor = s.bkColor;
    dc->bkMode = s.bkMode; dc->x = s.x; dc->y = s.y; dc->clipped = s.clipped; dc->clip = s.clip; return TRUE;
}
int IntersectClipRect(HDC dc, int l, int t, int r, int b) {
    RECT c{l, t, r, b};
    if (dc->clipped) c = {std::max(c.left, dc->clip.left), std::max(c.top, dc->clip.top), std::min(c.right, dc->clip.right), std::min(c.bottom, dc->clip.bottom)};
    dc->clip = c; dc->clipped = true; return 1;
}
BOOL RoundRect(HDC dc, int l, int t, int r, int b, int, int) { return Rectangle(dc, l, t, r, b); }
int FrameRect(HDC dc, const RECT* r, HBRUSH brush) {
    const RECT sides[] = {{r->left, r->top, r->right, r->top + 1}, {r->left, r->bottom - 1, r->right, r->bottom},
                          {r->left, r->top, r->left + 1, r->bottom}, {r->right - 1, r->top, r->right, r->bottom}};
    for (auto& side : sides) FillRect(dc, &side, brush);
    return 1;
}
// Source parallelogram: dest[0] upper left, dest[1] upper right, dest[2] lower left (affine, nearest pixel).
BOOL PlgBlt(HDC dc, const POINT* dest, HDC source, int sx, int sy, int sw, int sh, HBITMAP, int, int) {
    Surface d, s; if (!surface(dc, d) || !surface(source, s) || sw <= 0 || sh <= 0) return FALSE;
    const double ux = dest[1].x - dest[0].x, uy = dest[1].y - dest[0].y, vx = dest[2].x - dest[0].x, vy = dest[2].y - dest[0].y;
    const double det = ux * vy - uy * vx; if (std::abs(det) < 1e-9) return FALSE;
    const long x3 = dest[1].x + dest[2].x - dest[0].x, y3 = dest[1].y + dest[2].y - dest[0].y;
    const int left = int(std::max<long>(d.x0, std::min({dest[0].x, dest[1].x, dest[2].x, x3}))), right = int(std::min<long>(d.x1, std::max({dest[0].x, dest[1].x, dest[2].x, x3})));
    const int top = int(std::max<long>(d.y0, std::min({dest[0].y, dest[1].y, dest[2].y, y3}))), bottom = int(std::min<long>(d.y1, std::max({dest[0].y, dest[1].y, dest[2].y, y3})));
    for (int y = top; y < bottom; ++y) for (int x = left; x < right; ++x) {
        const double px = x + 0.5 - dest[0].x, py = y + 0.5 - dest[0].y;
        const double u = (px * vy - py * vx) / det, v = (py * ux - px * uy) / det;
        if (u < 0 || v < 0 || u >= 1 || v >= 1) continue;
        const int a = sx + int(u * sw), b = sy + int(v * sh);
        if (a >= 0 && b >= 0 && a < s.w && b < s.h) d.p[size_t(y) * d.w + x] = s.p[size_t(b) * s.w + a];
    }
    return TRUE;
}
