// OS input injection. One implementation per platform.
#pragma once
#include <string>

class Input {
public:
    Input();
    ~Input();
    Input(const Input&) = delete;
    Input& operator=(const Input&) = delete;
    void set(const std::string& action, bool down);  // "key:w", "mouse:left"
    void move(int dx, int dy);
    void scroll(int steps);                          // positive scrolls down
    void text(const std::string& utf8);
    void stick(int side, int x, int y);  // 0 left, 1 right; +y is down
    bool gamepad() const;                // virtual controller is plugged in
private:
    void* handle_ = nullptr;
};
