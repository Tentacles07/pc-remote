// Desktop window: QR code, link, connection status and firewall setup.
#include <windows.h>
#include <shellapi.h>
#include "app.hpp"
#include "qrcodegen.hpp"

namespace {
std::string link;
bool padReady = false;
HFONT font(int size, int weight) {
    return CreateFontA(-size, 0, 0, 0, weight, 0, 0, 0, DEFAULT_CHARSET, 0, 0, CLEARTYPE_QUALITY, 0, "Segoe UI");
}
void fill(HDC dc, int x, int y, int w, int h, COLORREF c) {
    RECT r{x, y, x + w, y + h};
    HBRUSH b = CreateSolidBrush(c);
    FillRect(dc, &r, b);
    DeleteObject(b);
}
void write(HDC dc, int y, const char* s, int size, int weight, COLORREF c) {
    HFONT f = font(size, weight);
    HGDIOBJ old = SelectObject(dc, f);
    SetTextColor(dc, c);
    RECT r{0, y, 420, y + size * 2};
    DrawTextA(dc, s, -1, &r, DT_CENTER | DT_SINGLELINE);
    SelectObject(dc, old);
    DeleteObject(f);
}
void paint(HWND wnd) {
    PAINTSTRUCT ps;
    HDC dc = BeginPaint(wnd, &ps);
    fill(dc, 0, 0, 420, 600, RGB(16, 38, 43));
    SetBkMode(dc, TRANSPARENT);
    write(dc, 20, "PC Remote", 28, FW_BOLD, RGB(232, 244, 241));
    write(dc, 62, "Scan with your phone camera (same Wi-Fi)", 15, FW_NORMAL, RGB(170, 200, 195));
    const auto qr = qrcodegen::QrCode::encodeText(link.c_str(), qrcodegen::QrCode::Ecc::MEDIUM);
    const int cell = 260 / (qr.getSize() + 8), side = cell * (qr.getSize() + 8), left = (420 - side) / 2;
    fill(dc, left, 100, side, side, RGB(255, 255, 255));
    for (int y = 0; y < qr.getSize(); ++y)
        for (int x = 0; x < qr.getSize(); ++x)
            if (qr.getModule(x, y)) fill(dc, left + (x + 4) * cell, 100 + (y + 4) * cell, cell, cell, RGB(0, 0, 0));
    write(dc, 374, link.c_str(), 15, FW_SEMIBOLD, RGB(255, 185, 56));
    const bool on = clients > 0;
    write(dc, 408, on ? "Phone connected" : "Waiting for your phone", 18, FW_SEMIBOLD,
          on ? RGB(89, 227, 155) : RGB(255, 140, 130));
    write(dc, 500, padReady ? "Virtual Xbox 360 controller: ready" : "Install the driver, then restart this app",
          15, FW_SEMIBOLD, padReady ? RGB(89, 227, 155) : RGB(255, 185, 56));
    EndPaint(wnd, &ps);
}
void copyLink(HWND wnd) {
    if (!OpenClipboard(wnd)) return;
    EmptyClipboard();
    if (HGLOBAL mem = GlobalAlloc(GMEM_MOVEABLE, link.size() + 1)) {
        memcpy(GlobalLock(mem), link.c_str(), link.size() + 1);
        GlobalUnlock(mem);
        SetClipboardData(CF_TEXT, mem);
    }
    CloseClipboard();
}
LRESULT CALLBACK proc(HWND wnd, UINT msg, WPARAM wp, LPARAM lp) {
    switch (msg) {
    case WM_PAINT: paint(wnd); return 0;
    case WM_TIMER: {
        static int last = 0;
        if (clients != last) { last = clients; InvalidateRect(wnd, nullptr, FALSE); }
        return 0;
    }
    case WM_COMMAND:
        if (LOWORD(wp) == 1) copyLink(wnd);
        if (LOWORD(wp) == 2)  // Asks for administrator approval.
            ShellExecuteA(wnd, "runas", "netsh",
                          "advfirewall firewall add rule name=\"PC Remote\" dir=in action=allow "
                          "protocol=TCP localport=8080 profile=private", nullptr, SW_HIDE);
        if (LOWORD(wp) == 3)
            ShellExecuteA(wnd, "open", "https://github.com/nefarius/ViGEmBus/releases", nullptr, nullptr, SW_SHOW);
        return 0;
    case WM_DESTROY: PostQuitMessage(0); return 0;
    }
    return DefWindowProcA(wnd, msg, wp, lp);
}
}  // namespace

void showWindow(const std::string& url, bool gamepad) {
    link = url;
    padReady = gamepad;
    WNDCLASSA wc{};
    wc.lpfnWndProc = proc;
    wc.hInstance = GetModuleHandleA(nullptr);
    wc.hCursor = LoadCursorA(nullptr, IDC_ARROW);
    wc.lpszClassName = "PcRemote";
    RegisterClassA(&wc);
    const DWORD style = WS_OVERLAPPED | WS_CAPTION | WS_SYSMENU | WS_MINIMIZEBOX;
    RECT r{0, 0, 420, 580};
    AdjustWindowRect(&r, style, FALSE);
    HWND wnd = CreateWindowA("PcRemote", "PC Remote", style, CW_USEDEFAULT, CW_USEDEFAULT,
                             r.right - r.left, r.bottom - r.top, nullptr, nullptr, wc.hInstance, nullptr);
    auto button = [&](const char* text, int x, int id) {
        CreateWindowA("BUTTON", text, WS_CHILD | WS_VISIBLE, x, 452, 180, 38, wnd,
                      reinterpret_cast<HMENU>(static_cast<INT_PTR>(id)), wc.hInstance, nullptr);
    };
    button("Copy link", 20, 1);
    button("Allow through firewall", 220, 2);
    if (!padReady)
        CreateWindowA("BUTTON", "Get controller driver", WS_CHILD | WS_VISIBLE, 110, 530, 200, 38, wnd,
                      reinterpret_cast<HMENU>(static_cast<INT_PTR>(3)), wc.hInstance, nullptr);
    SetTimer(wnd, 1, 500, nullptr);
    ShowWindow(wnd, SW_SHOW);
    MSG msg;
    while (GetMessageA(&msg, nullptr, 0, 0) > 0) { TranslateMessage(&msg); DispatchMessageA(&msg); }
}
