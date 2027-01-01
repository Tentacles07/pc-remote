// Removes the firewall rules, temp files, app and (if confirmed) the ViGEmBus driver.
#include <windows.h>
#include <shellapi.h>
#include <string>
#include <vector>

// Runs a program (elevated if asked) and returns its exit code, or -1 if it did not start.
int run(const wchar_t* verb, const wchar_t* file, const std::wstring& args) {
    SHELLEXECUTEINFOW info{};
    info.cbSize = sizeof info;
    info.fMask = SEE_MASK_NOCLOSEPROCESS;
    info.lpVerb = verb;
    info.lpFile = file;
    info.lpParameters = args.c_str();
    info.nShow = SW_HIDE;
    if (!ShellExecuteExW(&info) || !info.hProcess) return -1;
    WaitForSingleObject(info.hProcess, INFINITE);
    DWORD code = 1;
    GetExitCodeProcess(info.hProcess, &code);
    CloseHandle(info.hProcess);
    return static_cast<int>(code);
}

// Finds the MSI product code of ViGEmBus in the installed-programs list.
std::wstring driverCode() {
    for (REGSAM view : {KEY_WOW64_64KEY, KEY_WOW64_32KEY}) {
        HKEY root;
        if (RegOpenKeyExW(HKEY_LOCAL_MACHINE, L"SOFTWARE\\Microsoft\\Windows\\CurrentVersion\\Uninstall",
                          0, KEY_READ | view, &root) != ERROR_SUCCESS) continue;
        wchar_t key[256], name[256];
        std::wstring found;
        for (DWORD i = 0; found.empty(); ++i) {
            DWORD len = 256;
            if (RegEnumKeyExW(root, i, key, &len, nullptr, nullptr, nullptr, nullptr) != ERROR_SUCCESS) break;
            DWORD bytes = sizeof name;
            if (key[0] != L'{' || RegGetValueW(root, key, L"DisplayName", RRF_RT_REG_SZ, nullptr, name, &bytes) != ERROR_SUCCESS) continue;
            const std::wstring n = name;
            if (n.find(L"ViGEm") != n.npos || n.find(L"Virtual Gamepad Emulation Bus") != n.npos) found = key;
        }
        RegCloseKey(root);
        if (!found.empty()) return found;
    }
    return L"";
}

int WINAPI wWinMain(HINSTANCE, HINSTANCE, PWSTR, int) {
    const wchar_t* title = L"Uninstall PC Remote";
    if (MessageBoxW(nullptr, L"Remove PC Remote, its firewall rules and temporary files?", title,
                    MB_YESNO | MB_ICONQUESTION) != IDYES) return 0;

    wchar_t buf[MAX_PATH];
    GetModuleFileNameW(nullptr, buf, MAX_PATH);
    const std::wstring self = buf, dir = self.substr(0, self.find_last_of(L'\\') + 1);
    const std::wstring app = dir + L"pc-remote.exe";
    std::wstring report;

    if (HWND wnd = FindWindowW(L"PcRemote", nullptr)) {
        PostMessageW(wnd, WM_CLOSE, 0, 0);
        Sleep(1500);
    }

    const std::wstring byName = L"advfirewall firewall delete rule name=\"PC Remote\"";
    const std::wstring byPath = L"advfirewall firewall delete rule name=all program=\"" + app + L"\"";
    const bool ran = run(L"runas", L"netsh.exe", byName) >= 0 && run(L"runas", L"netsh.exe", byPath) >= 0;
    report += ran ? L"Firewall rules: removal run.\n" : L"Firewall rules: NOT removed.\n";

    const std::wstring code = driverCode();
    if (code.empty()) {
        report += L"Controller driver: not found in installed programs.\n";
    } else if (MessageBoxW(nullptr, L"Also remove the ViGEmBus controller driver?\n\nOther apps (such as DS4Windows) "
                           L"may use it. Choose No if unsure.", title, MB_YESNO | MB_DEFBUTTON2 | MB_ICONWARNING) == IDYES) {
        const int r = run(L"runas", L"msiexec.exe", L"/x " + code + L" /passive /norestart");
        report += r == 0 ? L"Controller driver: removed.\n"
                : r == 3010 ? L"Controller driver: removed, restart your PC.\n"
                            : L"Controller driver: NOT removed. Try Windows Settings > Apps.\n";
    } else {
        report += L"Controller driver: kept.\n";
    }

    wchar_t temp[MAX_PATH];
    if (GetTempPathW(MAX_PATH, temp)) {
        WIN32_FIND_DATAW f;
        HANDLE h = FindFirstFileW((std::wstring(temp) + L"ViGEmBus_setup_*.exe").c_str(), &f);
        if (h != INVALID_HANDLE_VALUE) {
            do DeleteFileW((std::wstring(temp) + f.cFileName).c_str()); while (FindNextFileW(h, &f));
            FindClose(h);
        }
    }

    const bool gone = DeleteFileW(app.c_str()) || GetLastError() == ERROR_FILE_NOT_FOUND;
    DeleteFileW((dir + L"ViGEmBus_LICENSE.txt").c_str());
    report += gone ? L"App file: removed.\n" : L"App file: NOT removed. Close it and delete it by hand.\n";
    report += L"Delete uninstall.exe by hand.\n";
    report += L"\nTo clear saved layouts, delete this site's data in your phone's browser.";
    MessageBoxW(nullptr, report.c_str(), title, MB_ICONINFORMATION);

    return 0;
}
