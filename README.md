# PC Remote

Use your phone as a game controller, touchpad and keyboard for your Windows PC. A small C++ program runs on the PC and serves the controller to your phone’s browser, so there is nothing to install on the phone.

> **Status: early development.** The phone page and server have been tested on Linux with a simulated phone screen. The Windows program is cross-compiled and has not been fully verified.

## Features
- Virtual Xbox 360 controller with analog sticks (needs ViGEmBus)
- Touchpad (tap, two-finger tap, two-finger scroll), keyboard and media keys
- Presets: Gamepad, Xbox, DualShock, PlayStation and Nintendo styles
- Layout editor: drag, resize, add and delete controls
- Import `.mlo` and `.json` layouts, export `.json`
- QR code pairing and automatic reconnection

## Requirements
- Windows 10 or 11 (64-bit)
- A phone with a modern browser on the same network
- [ViGEmBus](https://github.com/nefarius/ViGEmBus/releases) for controller support. It is no longer maintained.

## Getting started
1. Run `pc-remote.exe`.
2. Click **Allow through firewall** and set your Wi-Fi network to **Private**.
3. To use the controller, install ViGEmBus and restart the app.
4. Scan the QR code with your phone and hold it sideways.

## Building
### Windows (Visual Studio 2022, CMake, vcpkg)
    vcpkg install boost-asio boost-beast boost-json
    cmake -S . -B build -DCMAKE_TOOLCHAIN_FILE=<vcpkg>/scripts/buildsystems/vcpkg.cmake
    cmake --build build --config Release

### Linux (X11, for development; no virtual controller)
    sudo apt install g++ cmake libboost-dev libx11-dev libxtst-dev
    cmake -S . -B build
    cmake --build build

## How it works
| Path | Purpose |
|---|---|
| `src/main.cpp` | HTTP and WebSocket server (port 8080) |
| `src/input_win.cpp` | Keyboard, mouse and virtual controller |
| `src/input_x11.cpp` | Linux test backend |
| `src/gui_win.cpp` | Desktop window |
| `src/uninstall.cpp` | Uninstaller |
| `web/index.html` | Phone interface, embedded at build time |

Messages are JSON text frames: `auth`, `down`, `up`, `move`, `stick`, `scroll`, `text` and `ping`. Held inputs are released after 1.5 s of silence.

## Security
Traffic is **not encrypted**. Anyone who can watch your network can read the access token and what you type. Use it only on a trusted network, never forward port 8080 to the internet, and don’t type passwords through it.

The executables are unsigned, so antivirus software may flag them.

## Limitations
- No screen streaming, file transfer or motion sensors
- Sliders, images and some other `.mlo` features are skipped on import
- LT and RT are on/off only
- Layouts are stored per phone browser and may be lost if the PC’s IP address changes
- Some anti-cheat software rejects virtual controllers

## Uninstall
Put `uninstall.exe` beside `pc-remote.exe` and run it. It asks before removing ViGEmBus, which other apps may use.

## Credits
- [ViGEmClient](https://github.com/nefarius/ViGEmClient) by Nefarius (MIT)
- [QR Code generator](https://github.com/nayuki/QR-Code-generator) by Project Nayuki (MIT)
- [Boost](https://www.boost.org)
- Preset layouts converted from work by mongoose_0, Savic2003 and tanuj
- This project is completely vibe coded with help of claude.
  
This is an independent project, not affiliated with Monect, Microsoft, Sony or Nintendo.

## Screenshots
<img width="526" height="750" alt="Screenshot 2027-01-01 204304" src="https://github.com/user-attachments/assets/08f5f974-a264-4252-93fd-13d4f4c6a1be" />

<img width="1600" height="757" alt="WhatsApp Image 2027-01-01 at 8 47 15 PM" src="https://github.com/user-attachments/assets/47fd7122-0f33-4d73-a4be-6d474c4e06df" />

<img width="1600" height="757" alt="WhatsApp Image 2027-01-01 at 8 47 15 PM (1)" src="https://github.com/user-attachments/assets/a21a3dad-11f8-4e7a-850b-866ef21f676c" />

<img width="1600" height="757" alt="WhatsApp Image 2027-01-01 at 8 47 14 PM" src="https://github.com/user-attachments/assets/e4472f23-a1db-4c2a-a37b-871f121da3ae" />
