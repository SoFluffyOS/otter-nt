// The time of a message is on the clock of GetTickCount, also on a device that slept for hours since it was started. SDL leaves out all
// moves of the mouse from before it put the pointer somewhere: with an older time on them the mouse does nothing in games made with it.
#include <windows.h>
#include <stdio.h>
#pragma comment(lib, "user32")

static bool now(DWORD time) {
    const int since = (int)(GetTickCount() - time);
    return since >= 0 && since < 2000;
}
static const char* yes(bool b) { return b ? "yes" : "no"; }

// The time of the next message like this one, 1 if none comes.
static DWORD time_of(UINT message, HWND w) {
    const DWORD end = GetTickCount() + 3000;
    while ((int)(end - GetTickCount()) > 0) {
        MSG m;
        while (PeekMessageW(&m, 0, 0, 0, PM_REMOVE)) {
            if (m.message == message && m.hwnd == w) return m.time == (DWORD)GetMessageTime() ? m.time : 1;
            DispatchMessageW(&m);
        }
        MsgWaitForMultipleObjects(0, 0, FALSE, 50, QS_ALLINPUT);
    }
    return 1;
}

static bool g_key, g_event;
static LRESULT CALLBACK on_key(int code, WPARAM wp, LPARAM lp) {
    if (code == HC_ACTION && ((KBDLLHOOKSTRUCT*)lp)->vkCode == 'A') g_key = now(((KBDLLHOOKSTRUCT*)lp)->time);
    return CallNextHookEx(0, code, wp, lp);
}
static void CALLBACK on_event(HWINEVENTHOOK, DWORD, HWND, LONG, LONG, DWORD, DWORD time) { g_event = now(time); }

int main() {
    HINSTANCE self = GetModuleHandleW(0);
    WNDCLASSW wc = {0, DefWindowProcW, 0, 0, self, 0, 0, 0, 0, L"messagetime"};
    RegisterClassW(&wc);
    HHOOK keys = SetWindowsHookExW(WH_KEYBOARD_LL, on_key, self, 0);
    HWINEVENTHOOK events = SetWinEventHook(EVENT_OBJECT_NAMECHANGE, EVENT_OBJECT_NAMECHANGE, 0, on_event, GetCurrentProcessId(), 0, WINEVENT_OUTOFCONTEXT);
    HWND w = CreateWindowW(L"messagetime", L"time", WS_POPUP | WS_VISIBLE, 100, 100, 300, 200, 0, 0, self, 0);
    SetForegroundWindow(w);
    SetFocus(w);
    NotifyWinEvent(EVENT_OBJECT_NAMECHANGE, w, OBJID_CLIENT, 0);

    PostMessageW(w, WM_APP, 0, 0);
    const bool posted = now(time_of(WM_APP, w));
    SetTimer(w, 1, 10, 0);
    const bool timer = now(time_of(WM_TIMER, w));
    KillTimer(w, 1);
    INPUT in = {INPUT_KEYBOARD};
    in.ki.wVk = 'A';
    SendInput(1, &in, sizeof in);
    const bool key = now(time_of(WM_KEYDOWN, w));
    in.ki.dwFlags = KEYEVENTF_KEYUP;
    SendInput(1, &in, sizeof in);
    time_of(WM_KEYUP, w);

    SetCapture(w);  // whatever window is under it
    SetCursorPos(200, 200);
    const DWORD put = GetTickCount();
    MSG m;
    while (PeekMessageW(&m, 0, 0, 0, PM_REMOVE)) DispatchMessageW(&m);
    Sleep(50);
    INPUT move = {INPUT_MOUSE};
    move.mi.dx = 5;
    move.mi.dwFlags = MOUSEEVENTF_MOVE;
    SendInput(1, &move, sizeof move);
    const DWORD moved = time_of(WM_MOUSEMOVE, w);

    printf("as GetTickCount says: a message that is posted: %s, a timer's: %s, the mouse's: %s, a key's: %s\n", yes(posted), yes(timer), yes(now(moved)), yes(key));
    printf("to a hook: a key: %s, a window's event: %s\n", yes(g_key), yes(g_event));
    printf("after the pointer was put somewhere, a move is newer than that: %s\n", yes((int)(moved - put) > 0));
    UnhookWinEvent(events);
    UnhookWindowsHookEx(keys);
    return 0;
}
