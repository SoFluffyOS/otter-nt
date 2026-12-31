// A letter in a picture of its own, just as large as Windows says the letter is. Older versions of Skia, as in the browser that a game
// brings along, make a large font a quarter as large that way: they ask with a matrix, which also turns it upside down, and draw with the world's.
#include <windows.h>
#include <stdio.h>
#include <string.h>
#pragma comment(lib, "gdi32")

static HDC g_dc;

// All the ink of a glyph drawn a quarter as large into a picture of w by h, with its place (x, y) in the corner.
static long ink(WORD glyph, int w, int h, int x, int y) {
    BITMAPINFO bi = {};
    bi.bmiHeader = {sizeof bi.bmiHeader, w, h, 1, 32, BI_RGB};
    unsigned* bits;
    HBITMAP bm = CreateDIBSection(g_dc, &bi, DIB_RGB_COLORS, (void**)&bits, 0, 0);
    HGDIOBJ old = SelectObject(g_dc, bm);
    memset(bits, 0, w * h * 4);
    XFORM there = {0.25f, 0, 0, 0.25f, (float)-x, (float)-y}, none = {1, 0, 0, 1, 0, 0};
    SetWorldTransform(g_dc, &there);
    ExtTextOutW(g_dc, 0, 0, ETO_GLYPH_INDEX, 0, (LPCWSTR)&glyph, 1, 0);
    GdiFlush();
    long sum = 0;
    for (int i = 0; i < w * h; i++) sum += bits[i] & 0xFF;
    SetWorldTransform(g_dc, &none);
    DeleteObject(SelectObject(g_dc, old));
    return sum;
}

static bool near_to(int a, int b) { return a - b <= 1 && b - a <= 1; }

int main() {
    g_dc = CreateCompatibleDC(0);
    SetGraphicsMode(g_dc, GM_ADVANCED);
    SetBkMode(g_dc, TRANSPARENT);
    SetTextAlign(g_dc, TA_LEFT | TA_BASELINE);
    SetTextColor(g_dc, 0xFFFFFF);
    HFONT large = CreateFontW(-64, 0, 0, 0, 400, 0, 0, 0, DEFAULT_CHARSET, 0, 0, ANTIALIASED_QUALITY, 0, L"Verdana");
    HFONT small = CreateFontW(-16, 0, 0, 0, 400, 0, 0, 0, DEFAULT_CHARSET, 0, 0, ANTIALIASED_QUALITY, 0, L"Verdana");
    const MAT2 same = {{0, 1}, {0, 0}, {0, 0}, {0, 1}}, quarter = {{0x4000, 0}, {0, 0}, {0, 0}, {0x4000, 0}}, flipped = {{0x4000, 0}, {0, 0}, {0, 0}, {0xC000, -1}};
    int sizes = 0, places = 0, upside = 0, whole = 0, steps = 0, all = 0;
    for (const wchar_t* c = L"You are playing v1.6 @"; *c; c++) {
        if (*c == ' ') continue;
        all++;
        WORD glyph;
        GetGlyphIndicesW(g_dc, c, 1, &glyph, 0);
        const UINT format = GGO_METRICS | GGO_GLYPH_INDEX;
        GLYPHMETRICS want, got, down;
        SelectObject(g_dc, small);
        GetGlyphIndicesW(g_dc, c, 1, &glyph, 0);
        GetGlyphOutlineW(g_dc, glyph, format, &want, 0, 0, &same);
        SelectObject(g_dc, large);
        GetGlyphOutlineW(g_dc, glyph, format, &got, 0, 0, &quarter);
        GetGlyphOutlineW(g_dc, glyph, format, &down, 0, 0, &flipped);
        sizes += near_to(got.gmBlackBoxX, want.gmBlackBoxX) && near_to(got.gmBlackBoxY, want.gmBlackBoxY);
        places += near_to(got.gmptGlyphOrigin.x, want.gmptGlyphOrigin.x) && near_to(got.gmptGlyphOrigin.y, want.gmptGlyphOrigin.y);
        steps += near_to(got.gmCellIncX, want.gmCellIncX) && !got.gmCellIncY;
        // Upside down its lower edge is the upper one, as far below the line as it was above.
        upside += down.gmBlackBoxY == got.gmBlackBoxY && down.gmptGlyphOrigin.y - (int)down.gmBlackBoxY == -got.gmptGlyphOrigin.y;
        const long there = ink(glyph, got.gmBlackBoxX, got.gmBlackBoxY, got.gmptGlyphOrigin.x, -got.gmptGlyphOrigin.y);
        whole += there > 0 && there == ink(glyph, 64, 64, -20, -30);
    }
    auto yes = [&](int n) { return n == all ? "yes" : "no"; };
    printf("a quarter of a large letter: as large as a small one: %s, at its place: %s, as far to the next: %s\n", yes(sizes), yes(places), yes(steps));
    printf("upside down: %s, all of it fits into a picture of that size: %s\n", yes(upside), yes(whole));
    return 0;
}
