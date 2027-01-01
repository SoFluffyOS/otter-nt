// The two buttons at a mouse's side: their messages with which of them it was, in a window and in its frame, twice in a row, the keys
// they count as, raw input, a hook, and the command that Windows makes of them, which goes from a control to the window around it.
#include <windows.h>
#include <cstdio>

static HWND g_window, g_child;
static bool g_quiet;

static const char* name(HWND w) { return w == g_child ? "child" : "window"; }

static LRESULT CALLBACK proc(HWND w, UINT m, WPARAM wp, LPARAM lp) {
    const int vk = HIWORD(wp) == XBUTTON1 ? VK_XBUTTON1 : VK_XBUTTON2;
    if (m == WM_XBUTTONDOWN || m == WM_XBUTTONUP || m == WM_XBUTTONDBLCLK)
        printf("%s: button %d %s, keys %x, held %d\n", name(w), HIWORD(wp), m == WM_XBUTTONUP ? "up" : m == WM_XBUTTONDOWN ? "down" : "twice",
               LOWORD(wp), GetKeyState(vk) < 0);
    if (m == WM_NCXBUTTONDOWN || m == WM_NCXBUTTONUP)
        printf("%s: frame, button %d %s, part %d\n", name(w), HIWORD(wp), m == WM_NCXBUTTONUP ? "up" : "down", LOWORD(wp));
    if (m == WM_APPCOMMAND)
        printf("%s: command %d, by %x, from the %s\n", name(w), GET_APPCOMMAND_LPARAM(lp), GET_DEVICE_LPARAM(lp), name(reinterpret_cast<HWND>(wp)));
    if (m == WM_PARENTNOTIFY && LOWORD(wp) == WM_XBUTTONDOWN) printf("%s: button %d in a child\n", name(w), HIWORD(wp));
    if (m == WM_INPUT) {
        RAWINPUT r{};
        UINT size = sizeof r;
        GetRawInputData(reinterpret_cast<HRAWINPUT>(lp), RID_INPUT, &r, &size, sizeof(RAWINPUTHEADER));
        if (r.data.mouse.usButtonFlags) printf("raw %x\n", r.data.mouse.usButtonFlags);
    }
    return DefWindowProcW(w, m, wp, lp);
}

static LRESULT CALLBACK hook(int code, WPARAM m, LPARAM lp) {
    const auto& h = *reinterpret_cast<MSLLHOOKSTRUCT*>(lp);
    if (code == HC_ACTION && m != WM_MOUSEMOVE) printf("hook: %x, button %d\n", static_cast<unsigned>(m), HIWORD(h.mouseData));
    if (g_quiet && m != WM_MOUSEMOVE) return 1;
    return CallNextHookEx(nullptr, code, m, lp);
}

static void pump(DWORD ms) {
    MSG m;
    for (const DWORD until = GetTickCount() + ms; static_cast<int>(until - GetTickCount()) > 0; Sleep(5))
        while (PeekMessageW(&m, nullptr, 0, 0, PM_REMOVE)) DispatchMessageW(&m);
}

static void button(DWORD flags, DWORD which) {
    INPUT i{};
    i.type = INPUT_MOUSE;
    i.mi.dwFlags = flags, i.mi.mouseData = which;
    SendInput(1, &i, sizeof i);
    pump(40);
}

static void click(DWORD which) { button(MOUSEEVENTF_XDOWN, which), button(MOUSEEVENTF_XUP, which); }

static void go(int x, int y) {
    SetCursorPos(x, y);
    pump(40);
}

int main() {
    setvbuf(stdout, nullptr, _IONBF, 0);
    WNDCLASSW c{};
    c.style = CS_DBLCLKS;
    c.lpfnWndProc = proc, c.lpszClassName = L"sidebuttons";
    RegisterClassW(&c);
    g_window = CreateWindowW(L"sidebuttons", L"sidebuttons", WS_OVERLAPPEDWINDOW | WS_VISIBLE, 100, 100, 500, 400, nullptr, nullptr, nullptr, nullptr);
    g_child = CreateWindowW(L"sidebuttons", L"", WS_CHILD | WS_VISIBLE, 0, 0, 100, 100, g_window, nullptr, nullptr, nullptr);
    SetForegroundWindow(g_window);
    pump(200);
    POINT p{200, 200};
    ClientToScreen(g_window, &p);

    go(p.x, p.y);
    click(XBUTTON1);
    click(XBUTTON2);  // not twice: it is the other one
    click(XBUTTON2);
    puts("-- together with the left one");
    button(MOUSEEVENTF_LEFTDOWN, 0);
    click(XBUTTON1);
    button(MOUSEEVENTF_LEFTUP, 0);
    printf("held: %d %d\n", GetAsyncKeyState(VK_XBUTTON1) < 0, GetAsyncKeyState(VK_XBUTTON2) < 0);
    puts("-- in a child");
    go(p.x - 150, p.y - 150);
    click(XBUTTON1);
    puts("-- in the frame");
    go(p.x, p.y - 210);
    click(XBUTTON2);
    puts("-- raw, and a hook");
    go(p.x, p.y);
    RAWINPUTDEVICE d{1, 2, 0, g_window};
    RegisterRawInputDevices(&d, 1, sizeof d);
    HHOOK h = SetWindowsHookExW(WH_MOUSE_LL, hook, GetModuleHandleW(nullptr), 0);
    click(XBUTTON1);
    Sleep(600);
    click(XBUTTON2);
    g_quiet = true;
    puts("-- a hook that keeps them");
    click(XBUTTON1);
    UnhookWindowsHookEx(h);
    return 0;
}
