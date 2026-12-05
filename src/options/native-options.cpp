// Selected controller and window behavior adapted from re4_tweaks 1.9.1.
#include "native-options.h"
#include "extras.h"
#include <algorithm>
#include <cwchar>

extern "C" volatile LONG extrasMask;

namespace {
constexpr DWORD base = 0x400000;
constexpr DWORD workAddress = 0xc06f3c, windowAddress = 0x10ecb30;
constexpr DWORD heldAddress = 0xc62f08, pressedAddress = 0xc62f10;
constexpr DWORD left = 0x08000000, right = 0x04000000;
constexpr DWORD intervalImmediate = 0x80000000u;
constexpr unsigned fullscreenMode = 0, borderlessMode = 1, windowedMode = 2;
BYTE* gameImage;
const wchar_t* iniPath;
int sensitivity = 100;
bool borderless;
int vsync = -1;
bool sprinting, runHeld, wantsReload;
unsigned flipHeld;
int preferredWidth, preferredHeight;

template <typename T>
T game(DWORD va)
{
    return reinterpret_cast<T>(gameImage + va - base);
}

template <typename T>
T& slot(DWORD va)
{
    return *game<T*>(va);
}

template <typename T>
T field(const BYTE* object, unsigned offset)
{
    return *reinterpret_cast<const T*>(object + offset);
}

bool enabled(Option option)
{
    return (InterlockedCompareExchange(&extrasMask, 0, 0) & (1L << static_cast<unsigned>(option))) != 0;
}

bool saveValue(const wchar_t* section, const wchar_t* name, int value)
{
    wchar_t buffer[12];
    std::swprintf(buffer, std::size(buffer), L"%d", value);
    return WritePrivateProfileStringW(section, name, buffer, iniPath);
}

bool gameplay()
{
    const auto* work = slot<const BYTE*>(workAddress);
    constexpr DWORD menuOrScene = 0x14041000;
    return work && field<BYTE>(work, 0x20) == 3 && !(field<DWORD>(work, 0x501c) & menuOrScene) &&
           slot<BYTE>(0xc06f39) == 0;
}

void playOptionSound()
{
    game<void (__cdecl*)(int,int,int,int,int,int)>(0x40adc1)(0, 0x35, 0, 0, 0, 0);
}

bool monitorBounds(HWND window, RECT& rect)
{
    MONITORINFO monitor{};
    monitor.cbSize = sizeof monitor;
    if (!GetMonitorInfoW(MonitorFromWindow(window, MONITOR_DEFAULTTOPRIMARY), &monitor))
        return false;
    rect = monitor.rcMonitor;
    return true;
}

void undecorate(HWND window)
{
    const auto style = GetWindowLongW(window, GWL_STYLE);
    SetWindowLongW(window, GWL_STYLE, (style & ~WS_OVERLAPPEDWINDOW) | WS_POPUP);
}

void borderlessPosition(HWND window, const RECT& rect)
{
    undecorate(window);
    SetWindowPos(window, nullptr, rect.left, rect.top, rect.right - rect.left, rect.bottom - rect.top,
                 SWP_NOACTIVATE | SWP_NOZORDER | SWP_FRAMECHANGED);
}
}

void initNativeOptions(BYTE* image, const wchar_t* ini)
{
    gameImage = image;
    iniPath = ini;
    sensitivity = std::clamp<int>(GetPrivateProfileIntW(L"CONTROLLER", L"AimSensitivityPercent", 100, iniPath),
                                  50, 400);
    borderless = GetPrivateProfileIntW(L"DISPLAY", L"Borderless", 0, iniPath) == 1;
    vsync = static_cast<int>(GetPrivateProfileIntW(L"DISPLAY", L"Vsync", -1, iniPath));
    preferredWidth = static_cast<int>(GetPrivateProfileIntW(L"DISPLAY", L"WindowWidth", 0, iniPath));
    preferredHeight = static_cast<int>(GetPrivateProfileIntW(L"DISPLAY", L"WindowHeight", 0, iniPath));
}

int controllerSensitivity() { return sensitivity; }

bool setControllerSensitivity(int percent)
{
    percent = std::clamp(percent, 50, 400);
    if (percent == sensitivity || !saveValue(L"CONTROLLER", L"AimSensitivityPercent", percent))
        return false;
    sensitivity = percent;
    return true;
}

unsigned displayMode(bool fullscreen)
{
    return fullscreen ? fullscreenMode : borderless ? borderlessMode : windowedMode;
}

bool vsyncEnabled()
{
    return slot<DWORD>(0x10bdd34) != intervalImmediate;
}

void changeVideoOption(unsigned row)
{
    const DWORD buttons = slot<DWORD>(pressedAddress);
    const auto direction = buttons & (left | right);
    if (direction != left && direction != right)
        return;
    const bool fullscreen = slot<BYTE>(0xc2b7aa) != 0;
    if (row == 2) {
        const bool next = direction == right;
        if (next == vsyncEnabled() || !saveValue(L"DISPLAY", L"Vsync", next))
            return;
        vsync = next;
        game<void (__cdecl*)(int)>(0x93a7c0)(next);
    } else {
        const auto next = (displayMode(fullscreen) + (direction == right ? 1U : 2U)) % 3;
        const bool enteringBorderless = next == borderlessMode;
        if (!saveValue(L"DISPLAY", L"Borderless", enteringBorderless))
            return;
        if (enteringBorderless && !borderless) {
            preferredWidth = slot<int>(0x10edda0);
            preferredHeight = slot<int>(0x10edda4);
            saveValue(L"DISPLAY", L"WindowWidth", preferredWidth);
            saveValue(L"DISPLAY", L"WindowHeight", preferredHeight);
        }
        const bool wasBorderless = borderless;
        borderless = enteringBorderless;
        if (fullscreen != (next == fullscreenMode)) {
            game<void (__cdecl*)(int)>(0x403d73)(next == fullscreenMode);
        } else {
            const bool restoreSize = wasBorderless && !borderless && preferredWidth > 0 && preferredHeight > 0;
            optionDisplayReset(restoreSize ? preferredWidth : slot<int>(0x10edda0),
                               restoreSize ? preferredHeight : slot<int>(0x10edda4),
                               slot<int>(0x10c775c), slot<DWORD>(0x10bdd34), false, 0, 0);
        }
    }
    playOptionSound();
}

extern "C" double __cdecl optionAimScale()
{
    const double original = slot<double>(0xb107f0);
    const DWORD input = slot<DWORD>(0xc06f44);
    return input == 2 || input == 3 ? original * 100.0 / sensitivity : original;
}

extern "C" DWORD __cdecl optionSprint(DWORD buttons)
{
    constexpr DWORD forward = 1, aim = 0x10, run = 0x40;
    const bool down = (buttons & run) != 0;
    if (!enabled(Option::SprintToggle) || !gameplay() || !(buttons & forward) || (buttons & aim)) {
        sprinting = false;
        runHeld = down;
        return buttons;
    }
    if (down && !runHeld)
        sprinting = !sprinting;
    runHeld = down;
    return sprinting ? buttons | run : buttons & ~run;
}

extern "C" DWORD __cdecl optionInventoryFlip()
{
    if (!enabled(Option::KeyboardFlip) || GetForegroundWindow() != slot<HWND>(windowAddress)) {
        flipHeld = 0;
        return 0;
    }
    unsigned down = 0;
    if ((GetAsyncKeyState(VK_INSERT) | GetAsyncKeyState(VK_PRIOR)) & 0x8000) down |= 1;
    if ((GetAsyncKeyState(VK_HOME) | GetAsyncKeyState(VK_END)) & 0x8000) down |= 2;
    const unsigned pressed = down & ~flipHeld;
    flipHeld = down;
    return pressed & 1 ? 0x00300000 : pressed & 2 ? 0x00c00000 : 0;
}

extern "C" BOOL __cdecl optionAim()
{
    const BOOL original = game<BOOL (__cdecl*)()>(0x682ef0)();
    wantsReload = false;
    if (!enabled(Option::ReloadWithoutAim) || !gameplay())
        return original;

    const auto* work = slot<const BYTE*>(workAddress);
    const auto* player = slot<const BYTE*>(0xc57054);
    if (!player || field<BYTE>(work, 0x4fc0) == 0x2e)
        return original;
    const auto* holder = field<const BYTE*>(player, 0x7d8);
    const auto* weapon = holder ? field<BYTE*>(holder, 0x34) : nullptr;
    if (!weapon)
        return original;
    const DWORD input = slot<DWORD>(0xc06f44);
    DWORD button = 0x20;
    if (input == 2 || input == 3) {
        const auto* system = slot<const BYTE*>(0xc06f40);
        if (!system || slot<BYTE>(0xc50302))
            return original;
        button = field<BYTE>(system, 0xb) == 0 ? 0x40000000 : 0x10000;
    }
    if (slot<DWORD>(heldAddress) & button) {
        using Reloadable = bool (__thiscall*)(const BYTE*);
        wantsReload = (*reinterpret_cast<Reloadable* const*>(weapon))[0x4c / sizeof(void*)](weapon);
    }
    return original || wantsReload;
}

extern "C" bool __cdecl optionReload()
{
    const bool stock = game<bool (__cdecl*)()>(0x67c9a0)();
    return stock || (enabled(Option::ReloadWithoutAim) && wantsReload);
}

extern "C" DWORD __cdecl optionStartupInterval(DWORD original)
{
    return vsync == 0 ? intervalImmediate : vsync == 1 ? 1 : original;
}

extern "C" void __cdecl optionDisplayReset(int width, int height, int refresh, DWORD interval,
                                           int fullscreen, int x, int y)
{
    RECT bounds{};
    if (!fullscreen && borderless && monitorBounds(slot<HWND>(windowAddress), bounds)) {
        width = bounds.right - bounds.left;
        height = bounds.bottom - bounds.top;
    }
    game<void (__cdecl*)(int,int,int,DWORD,int,int,int)>(0x93a320)(
        width, height, refresh, optionStartupInterval(interval), fullscreen, x, y);
}

extern "C" BOOL WINAPI optionMoveWindow(HWND window, int x, int y, int width, int height, BOOL repaint)
{
    RECT bounds{};
    if (borderless && !slot<BYTE>(0xc2b7aa) && monitorBounds(window, bounds)) {
        borderlessPosition(window, bounds);
        return TRUE;
    }
    return MoveWindow(window, x, y, width, height, repaint);
}

extern "C" void __cdecl optionStartupWindow(HWND window)
{
    RECT bounds{};
    if (!window || !borderless || slot<BYTE>(0xc2b7aa) || !monitorBounds(window, bounds))
        return;
    const int width = bounds.right - bounds.left;
    const int height = bounds.bottom - bounds.top;
    slot<int>(0x10bdd00) = slot<int>(0x10edda0) = slot<int>(0x10ed720) = width;
    slot<int>(0x10bdd04) = slot<int>(0x10edda4) = slot<int>(0x10ed724) = height;
    borderlessPosition(window, bounds);
}
