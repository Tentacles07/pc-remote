#include <windows.h>
#include <ViGEm/Client.h>
#include <map>
#include "input.hpp"

namespace {
void keyboard(WORD vk, WORD scan, DWORD flags) {
    INPUT in{};
    in.type = INPUT_KEYBOARD;
    in.ki.wVk = vk;
    in.ki.wScan = scan;
    in.ki.dwFlags = flags;
    SendInput(1, &in, sizeof in);
}
void mouse(DWORD flags, int dx = 0, int dy = 0, int data = 0) {
    INPUT in{};
    in.type = INPUT_MOUSE;
    in.mi.dx = dx;
    in.mi.dy = dy;
    in.mi.mouseData = static_cast<DWORD>(data);
    in.mi.dwFlags = flags;
    SendInput(1, &in, sizeof in);
}
WORD virtualKey(const std::string& n) {
    static const std::map<std::string, WORD> keys{
        {"space", VK_SPACE}, {"enter", VK_RETURN}, {"esc", VK_ESCAPE}, {"tab", VK_TAB},
        {"backspace", VK_BACK}, {"shift", VK_SHIFT}, {"ctrl", VK_CONTROL}, {"alt", VK_MENU},
        {"win", VK_LWIN}, {"up", VK_UP}, {"down", VK_DOWN}, {"left", VK_LEFT},
        {"right", VK_RIGHT}, {"volup", VK_VOLUME_UP}, {"voldown", VK_VOLUME_DOWN},
        {"mute", VK_VOLUME_MUTE}, {"play", VK_MEDIA_PLAY_PAUSE}};
    if (auto it = keys.find(n); it != keys.end()) return it->second;
    if (n.size() != 1) return 0;
    const SHORT v = VkKeyScanA(n[0]);
    return v == -1 ? 0 : LOBYTE(v);
}

struct Pad {
    PVIGEM_CLIENT client = nullptr;
    PVIGEM_TARGET target = nullptr;
    XUSB_REPORT report{};
    void send() { vigem_target_x360_update(client, target, report); }
};
}  // namespace

Input::Input() {
    auto* client = vigem_alloc();
    if (!client) return;
    if (!VIGEM_SUCCESS(vigem_connect(client))) { vigem_free(client); return; }  // driver missing
    auto* target = vigem_target_x360_alloc();
    if (!VIGEM_SUCCESS(vigem_target_add(client, target))) {
        vigem_target_free(target);
        vigem_free(client);
        return;
    }
    handle_ = new Pad{client, target, {}};
}
Input::~Input() {
    auto* pad = static_cast<Pad*>(handle_);
    if (!pad) return;
    vigem_target_remove(pad->client, pad->target);
    vigem_target_free(pad->target);
    vigem_free(pad->client);
    delete pad;
}
bool Input::gamepad() const { return handle_ != nullptr; }
void Input::stick(int side, int x, int y) {
    auto* pad = static_cast<Pad*>(handle_);
    if (!pad) return;
    (side ? pad->report.sThumbRX : pad->report.sThumbLX) = static_cast<SHORT>(x);
    (side ? pad->report.sThumbRY : pad->report.sThumbLY) = static_cast<SHORT>(-y);
    pad->send();
}

void Input::set(const std::string& a, bool down) {
    if (a == "mouse:left") return mouse(down ? MOUSEEVENTF_LEFTDOWN : MOUSEEVENTF_LEFTUP);
    if (a == "mouse:right") return mouse(down ? MOUSEEVENTF_RIGHTDOWN : MOUSEEVENTF_RIGHTUP);
    if (auto* pad = static_cast<Pad*>(handle_); pad && a.rfind("gp:", 0) == 0) {
        static const std::map<std::string, WORD> buttons{
            {"up", 0x0001}, {"down", 0x0002}, {"left", 0x0004}, {"right", 0x0008},
            {"menu", 0x0010}, {"view", 0x0020}, {"ls", 0x0040}, {"rs", 0x0080},
            {"guide", 0x0400}, {"lb", 0x0100}, {"rb", 0x0200}, {"a", 0x1000}, {"b", 0x2000},
            {"x", 0x4000}, {"y", 0x8000}};
        const std::string n = a.substr(3);
        if (n == "lt") pad->report.bLeftTrigger = down ? 255 : 0;
        else if (n == "rt") pad->report.bRightTrigger = down ? 255 : 0;
        else if (auto it = buttons.find(n); it != buttons.end()) {
            if (down) pad->report.wButtons |= it->second;
            else pad->report.wButtons &= ~it->second;
        } else return;
        return pad->send();
    }
    if (a.rfind("key:", 0) != 0) return;
    const WORD vk = virtualKey(a.substr(4));
    if (!vk) return;
    DWORD flags = down ? 0 : KEYEVENTF_KEYUP;
    if ((vk >= VK_PRIOR && vk <= VK_DOWN) || vk == VK_LWIN) flags |= KEYEVENTF_EXTENDEDKEY;
    // Games often read scan codes, so send both.
    keyboard(vk, static_cast<WORD>(MapVirtualKeyA(vk, MAPVK_VK_TO_VSC)), flags);
}
void Input::move(int dx, int dy) { mouse(MOUSEEVENTF_MOVE, dx, dy); }
void Input::scroll(int steps) { mouse(MOUSEEVENTF_WHEEL, 0, 0, -steps * WHEEL_DELTA); }
void Input::text(const std::string& s) {
    const int n = MultiByteToWideChar(CP_UTF8, 0, s.data(), static_cast<int>(s.size()), nullptr, 0);
    std::wstring w(n, L'\0');
    MultiByteToWideChar(CP_UTF8, 0, s.data(), static_cast<int>(s.size()), w.data(), n);
    for (wchar_t c : w) {
        keyboard(0, c, KEYEVENTF_UNICODE);
        keyboard(0, c, KEYEVENTF_UNICODE | KEYEVENTF_KEYUP);
    }
}
