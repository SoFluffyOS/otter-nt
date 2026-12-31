// The scroll bars of a dark window stay dark when another window comes to the front, and when it comes back itself.
#include <windows.h>
#include <stdio.h>
#pragma comment(lib, "user32")
#pragma comment(lib, "gdi32")

static LRESULT CALLBACK proc(HWND w, UINT m, WPARAM wp, LPARAM lp) {
    if (m == WM_PAINT) {
        PAINTSTRUCT ps;
        HDC dc = BeginPaint(w, &ps);
        FillRect(dc, &ps.rcPaint, (HBRUSH)GetStockObject(BLACK_BRUSH));
        EndPaint(w, &ps);
        return 0;
    }
    return DefWindowProcW(w, m, wp, lp);
}

static void pump() {
    for (const DWORD end = GetTickCount() + 700; (int)(end - GetTickCount()) > 0; Sleep(10)) {
        MSG m;
        while (PeekMessageW(&m, 0, 0, 0, PM_REMOVE)) DispatchMessageW(&m);
    }
}

// How much of the vertical bar is light, in percent.
static int light(HWND w) {
    SCROLLBARINFO b = {sizeof b};
    GetScrollBarInfo(w, OBJID_VSCROLL, &b);
    RECT r;
    GetWindowRect(w, &r);
    OffsetRect(&b.rcScrollBar, -r.left, -r.top);
    HDC dc = GetWindowDC(w);
    int n = 0, all = 0;
    for (int y = b.rcScrollBar.top + 2; y < b.rcScrollBar.bottom - 2; y += 3)
        for (int x = b.rcScrollBar.left + 2; x < b.rcScrollBar.right - 2; x += 3) all++, n += GetGValue(GetPixel(dc, x, y)) > 200;
    ReleaseDC(w, dc);
    return all ? n * 100 / all : -1;
}

int main() {
    WNDCLASSW wc = {0, proc, 0, 0, GetModuleHandleW(0), 0, 0, 0, 0, L"barcolors"};
    RegisterClassW(&wc);
    HWND w = CreateWindowW(L"barcolors", L"dark", WS_OVERLAPPEDWINDOW | WS_VSCROLL | WS_VISIBLE, 20, 20, 400, 300, 0, 0, wc.hInstance, 0);
    SCROLLINFO si = {sizeof si, SIF_ALL, 0, 100, 10, 0};
    SetScrollInfo(w, SB_VERT, &si, TRUE);
    pump();
    printf("dark: %s\n", light(w) == 0 ? "yes" : "no");
    HWND other = CreateWindowW(L"barcolors", L"other", WS_OVERLAPPEDWINDOW | WS_VISIBLE, 450, 20, 100, 100, 0, 0, wc.hInstance, 0);
    SetForegroundWindow(other);
    pump();
    printf("behind another window: %s\n", light(w) == 0 ? "yes" : "no");
    SetForegroundWindow(w);
    pump();
    printf("in front again: %s\n", light(w) == 0 ? "yes" : "no");
    return 0;
}
