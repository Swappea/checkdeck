#include "CloseBox.h"

#if IBM
#ifndef NOMINMAX
#define NOMINMAX
#endif
#define WIN32_LEAN_AND_MEAN
#include <windows.h>

#include <cwchar>
#include <utility>

namespace {
HWND caught = nullptr;         // not in a class: Windows hands onOutside nothing of ours
WNDPROC theirs = nullptr;
bool pressed = false;

LRESULT CALLBACK onOutside(HWND h, UINT message, WPARAM w, LPARAM l) {
    if (message == WM_CLOSE || (message == WM_SYSCOMMAND && (w & 0xFFF0) == SC_CLOSE)) { pressed = true; return 0; }
    return CallWindowProcW(theirs, h, message, w, l);
}
bool stillCaught() { return caught && IsWindow(caught) && GetWindowLongPtrW(caught, GWLP_WNDPROC) == LONG_PTR(onOutside); }

BOOL CALLBACK findOurs(HWND h, LPARAM) {
    DWORD process = 0;
    wchar_t title[32] = L"";
    GetWindowThreadProcessId(h, &process);
    if (process != GetCurrentProcessId() || !IsWindowVisible(h)) return TRUE;
    GetWindowTextW(h, title, 32);
    if (std::wcscmp(title, L"CheckDeck") != 0) return TRUE;
    caught = h;
    return FALSE;
}
}

void catchCloseBox() {
    if (stillCaught()) return;
    caught = nullptr;
    EnumWindows(findOurs, 0);
    if (caught) theirs = WNDPROC(SetWindowLongPtrW(caught, GWLP_WNDPROC, LONG_PTR(onOutside)));
}
void letCloseBox() {
    if (stillCaught()) SetWindowLongPtrW(caught, GWLP_WNDPROC, LONG_PTR(theirs));
    caught = nullptr;
    pressed = false;
}
bool closeBoxPressed() { return std::exchange(pressed, false); }
#else
void catchCloseBox() {}
void letCloseBox() {}
bool closeBoxPressed() { return false; }
#endif
