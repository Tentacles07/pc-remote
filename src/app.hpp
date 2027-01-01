#pragma once
#include <atomic>
#include <string>
inline std::atomic<int> clients{0};
void showWindow(const std::string& url, bool gamepad);  // Windows only; blocks until closed
