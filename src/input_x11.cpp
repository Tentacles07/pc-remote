// Linux/X11 backend, mainly for testing. Text entry is ASCII only.
#include <X11/XF86keysym.h>
#include <X11/XKBlib.h>
#include <X11/extensions/XTest.h>
#include <X11/keysym.h>
#include <cstdio>
#include <map>
#include <stdexcept>
#include "input.hpp"

#define DPY static_cast<Display*>(handle_)

Input::Input() : handle_(XOpenDisplay(nullptr)) {
    if (!handle_) throw std::runtime_error("cannot open X display");
}
Input::~Input() { XCloseDisplay(DPY); }

// No virtual gamepad on Linux: log events so the protocol can be tested.
bool Input::gamepad() const { return false; }
void Input::stick(int side, int x, int y) { std::printf("stick %d %d %d\n", side, x, y); std::fflush(stdout); }

void Input::set(const std::string& a, bool down) {
    if (a.rfind("gp:", 0) == 0) { std::printf("%s %d\n", a.c_str(), down); std::fflush(stdout); }
    if (a == "mouse:left" || a == "mouse:right") {
        XTestFakeButtonEvent(DPY, a == "mouse:left" ? 1 : 3, down, 0);
    } else if (a.rfind("key:", 0) == 0) {
        static const std::map<std::string, KeySym> keys{
            {"space", XK_space}, {"enter", XK_Return}, {"esc", XK_Escape}, {"tab", XK_Tab},
            {"backspace", XK_BackSpace}, {"shift", XK_Shift_L}, {"ctrl", XK_Control_L},
            {"alt", XK_Alt_L}, {"win", XK_Super_L}, {"up", XK_Up}, {"down", XK_Down},
            {"left", XK_Left}, {"right", XK_Right}, {"volup", XF86XK_AudioRaiseVolume},
            {"voldown", XF86XK_AudioLowerVolume}, {"mute", XF86XK_AudioMute},
            {"play", XF86XK_AudioPlay}};
        const std::string n = a.substr(4);
        const auto it = keys.find(n);
        const KeySym sym = it != keys.end() ? it->second
                           : n.size() == 1 ? static_cast<unsigned char>(n[0]) : NoSymbol;
        if (const KeyCode code = XKeysymToKeycode(DPY, sym))
            XTestFakeKeyEvent(DPY, code, down, 0);
    }
    XFlush(DPY);
}
void Input::move(int dx, int dy) {
    XTestFakeRelativeMotionEvent(DPY, dx, dy, 0);
    XFlush(DPY);
}
void Input::scroll(int steps) {
    const unsigned button = steps > 0 ? 5 : 4;
    for (int i = 0; i < (steps > 0 ? steps : -steps); ++i) {
        XTestFakeButtonEvent(DPY, button, True, 0);
        XTestFakeButtonEvent(DPY, button, False, 0);
    }
    XFlush(DPY);
}
void Input::text(const std::string& s) {
    for (unsigned char c : s) {
        const KeyCode code = XKeysymToKeycode(DPY, c);
        if (c < 32 || c > 126 || !code) continue;
        const bool shift = XkbKeycodeToKeysym(DPY, code, 0, 0) != c;
        if (shift) set("key:shift", true);
        XTestFakeKeyEvent(DPY, code, True, 0);
        XTestFakeKeyEvent(DPY, code, False, 0);
        if (shift) set("key:shift", false);
    }
    XFlush(DPY);
}
