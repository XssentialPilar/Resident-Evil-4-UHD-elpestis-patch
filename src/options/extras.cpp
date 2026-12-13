#include "extras.h"
#include "startup-graphics.h"
#include "language-options.h"
#include "native-options.h"
#ifdef ELP_PS_PROMPTS
#include "ps-prompts.h"
#ifdef ELP_PS_HID
#include "ps-hid.h"
#endif
#endif
#include <algorithm>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <cwchar>

extern "C" {
volatile LONG extrasMask;
uintptr_t extrasPickupOriginal, extrasFilterOriginal, extrasSharpBuffer, extrasOriginalBuffer;
uintptr_t extrasAfterGrain, extrasWaterScale, extrasOriginalWater, extrasQuitOriginal, extrasAfterQuit;
uintptr_t extrasMenuSlot, extrasAfterParentRow, extrasStockHints, extrasFindString;
uintptr_t extrasAfterHint, extrasStockSelect, extrasParentContinue, extrasParentReturn;
uintptr_t extrasAfterPage, extrasStockPage;
uintptr_t extrasParentSetup, extrasAfterLogoCompare, extrasSkipLogo, extrasAudioTickOriginal;
uintptr_t afterArmor, skipArmor, afterFlip, rotateInventory, flipInput, afterSprint, sprintHeld;
uintptr_t afterVideoHint, afterVideoSelection, afterVideoChoice, videoBack;
uintptr_t afterControlRows, afterControlHint, afterControlAdjust, controlEnd;
uintptr_t presentInterval, startupWindow, afterStartupWindow, extrasQuitOriginalSound;

void shimPickup(), shimFilter(), shimSharp(), shimGrain(), shimWater(), shimQuit(), shimStickX(), shimStickY();
void shimParentRow(), shimParentHint(), shimParentSelect(), shimDispatch();
void shimParentSetup(), shimLogo(), shimRetireCue(), shimCueActivity(), shimCueStatus(), shimAudioTick(), shimSystemVolume(), shimMovieVolume();
void shimKnife(), shimArmor(), shimSensitivity(), shimSprint(), shimFlip(), shimAim(), shimReload();
void shimVideoRows(), shimVideoHint(), shimVideoSelection(), shimVideoChoice();
void shimControlRows(), shimControlHint(), shimControlAdjust(), shimControlSetup();
void shimStartInterval(), shimStartWindow(), shimDisplayReset(), shimMoveWindow();
}

namespace {
constexpr DWORD preferredBase = 0x400000;
constexpr DWORD menuAddress = 0xc66cec;
constexpr DWORD systemSaveAddress = 0xc06f40;
constexpr unsigned languageOffset = 8;
constexpr DWORD subtitleAddress = 0x4024b4;
constexpr DWORD optionsStateAddress = 0xc7987c;
constexpr DWORD parentSelectionAddress = 0xc7a00c;
constexpr unsigned extrasRow = 4, soundRow = 5, languageRow = 6;
constexpr BYTE extrasPage = 5, soundPage = 6, languagePage = 7;
constexpr unsigned selectedOffset = 0x160;
constexpr unsigned scrollOffset = 0x168;
constexpr unsigned repeatOffset = 0x178;
constexpr DWORD inputPressed = 0xc62f10;
constexpr DWORD inputRepeated = 0xc62f28;
constexpr DWORD up = 0x01000000, down = 0x02000000;
constexpr DWORD left = 0x08000000, right = 0x04000000, confirm = 0x80000000;

BYTE* gameImage;
wchar_t iniPath[MAX_PATH];
wchar_t eventPath[MAX_PATH];
bool firstFrame, saveFailed;
unsigned stockControlRows;
unsigned languageChoice;

void writeLog(HANDLE file, const char* line)
{
    if (file != INVALID_HANDLE_VALUE) {
        DWORD written;
        WriteFile(file, line, static_cast<DWORD>(std::strlen(line)), &written, nullptr);
    }
}

void logEvent(const char* label, const char* value)
{
    const HANDLE file = CreateFileW(eventPath, FILE_APPEND_DATA, FILE_SHARE_READ, nullptr, OPEN_EXISTING,
                                    FILE_ATTRIBUTE_NORMAL, nullptr);
    if (file == INVALID_HANDLE_VALUE)
        return;
    writeLog(file, label);
    writeLog(file, value);
    writeLog(file, "\r\n");
    CloseHandle(file);
}

BYTE* address(DWORD value)
{
    return gameImage + (value - preferredBase);
}

template <typename T>
T& field(BYTE* object, unsigned offset)
{
    return *reinterpret_cast<T*>(object + offset);
}

template <typename T>
T& global(DWORD value)
{
    return *reinterpret_cast<T*>(address(value));
}

template <typename T>
T function(DWORD value)
{
    return reinterpret_cast<T>(address(value));
}

unsigned language()
{
    const BYTE* systemSave = global<BYTE*>(systemSaveAddress);
    return systemSave ? systemSave[languageOffset] : 2;
}

void sound(unsigned id)
{
    function<void (__cdecl*)(int, int, int, int, int, int)>(0x40adc1)(0, id, 0, 0, 0, 0);
}

void centered(BYTE* menu, const char* text, float y, float scale)
{
    using Measure = float (__thiscall*)(BYTE*, const char*, float);
    using Draw = void (__thiscall*)(BYTE*, float*, const char*, float, float, DWORD, float);
    const float width = function<Measure>(0x4074d2)(menu, text, scale);
    float bounds[2]{};
    function<Draw>(0x408a35)(menu, bounds, text, (512.f - width) * .5f, y, field<DWORD>(menu, 0x8c), scale);
}

unsigned selected(BYTE* menu, unsigned count)
{
    const unsigned row = field<unsigned>(menu, selectedOffset);
    return row < count ? row : 0;
}

LONG settingsMask()
{
    return InterlockedCompareExchange(&extrasMask, 0, 0);
}

void setEnabled(unsigned row, bool enabled)
{
    const LONG mask = settingsMask();
    const LONG bit = 1L << row;
    const LONG next = enabled ? mask | bit : mask & ~bit;
    if (next == mask)
        return;

    const auto& setting = extrasSettings[row];
    if (!WritePrivateProfileStringW(setting.section, setting.key, enabled ? L"true" : L"false", iniPath)) {
        saveFailed = true;
        return;
    }
    InterlockedExchange(&extrasMask, next);
    saveFailed = false;
    sound(0x35);
    logEvent(enabled ? "Extras enabled " : "Extras disabled ", setting.name);
}

using Shim = void (*)();
using Instruction = std::array<BYTE, 22>;
struct Hook {
    DWORD site;
    unsigned length;
    Instruction expected;
    Shim handler;
    BYTE opcode = 0xe9;
    unsigned absoluteOperand = 0;
};
const Hook hooks[] = {
#ifdef ELP_PS_HID
    // Product filter and the three XInput 1.3 import thunks in the verified image.
    {0x9669bd, 5, {0xe8,0xa9,0xf9,0xa9,0xff}, reinterpret_cast<Shim>(nativePadClaim), 0xe8},
    {0xa6b18a, 6, {0xff,0x25,0xa4,0x0c,0x71,0x01}, reinterpret_cast<Shim>(nativePadWrite), 0xe9, 2},
    {0xa6b190, 6, {0xff,0x25,0xa8,0x0c,0x71,0x01}, reinterpret_cast<Shim>(nativePadRead), 0xe9, 2},
    {0xa6b196, 6, {0xff,0x25,0xac,0x0c,0x71,0x01}, reinterpret_cast<Shim>(nativePadCaps), 0xe9, 2},
#endif
#ifdef ELP_PS_PROMPTS
    // Both layout measurement and drawing must use the same localized legend.
    {0x6df296, 5, {0xe8,0xda,0x48,0xd2,0xff}, shimFooter, 0xe8},
    {0x6df314, 5, {0xe8,0x5c,0x48,0xd2,0xff}, shimFooter, 0xe8},
    {0x6df33e, 5, {0xe8,0x32,0x48,0xd2,0xff}, shimFooter, 0xe8},
    {0x6df38a, 5, {0xe8,0xe6,0x47,0xd2,0xff}, shimFooter, 0xe8},
    {0x9eeedc, 6, {0xff, 0x25, 0x18, 0x0d, 0x71, 0x01}, shimPromptLoad, 0xe9, 2},
    // The 2D renderer also binds textures directly through its own stage cache.
    {0x92df29, 5, {0x8b,0x7d,0x0c,0x8b,0xd9}, shimMenuTexture, 0xe8},
    {0x92f28f, 6, {0x3b,0x70,0x0c,0x8d,0x78,0x0c}, shimPageTexture, 0xe8},
    {0x93dbc9, 6, {0x8b,0x3d,0x2c,0xcb,0x0e,0x01}, shimSpriteTexture, 0xe8, 2},
    {0x93e26b, 6, {0x8b,0x3d,0x2c,0xcb,0x0e,0x01}, shimSpriteTexture, 0xe8, 2},
    {0x93e4b9, 6, {0x8b,0x35,0x2c,0xcb,0x0e,0x01}, shimPanelTexture, 0xe8, 2},
    {0x93f544, 8, {0x8b,0x3d,0x2c,0xcb,0x0e,0x01,0x8b,0xf0}, shimQuadTexture, 0xe8, 2},
    {0x93c2c4, 5, {0xa1, 0x2c, 0xcb, 0x0e, 0x01}, shimPromptBind, 0xe8, 1},
    {0x92e4c1, 8, {0x3b, 0x74, 0xb8, 0x0c, 0x8d, 0x5c, 0xb8, 0x0c}, shimPromptState, 0xe8},
    {0x74f992, 5, {0xe8, 0xde, 0x41, 0xcb, 0xff}, shimControllerName, 0xe8},
    {0x9644b3, 10, {0xc7, 0x05, 0x44, 0x6f, 0xc0, 0x00, 3, 0, 0, 0}, shimDirectPad, 0xe8, 2},
    {0x9645f5, 5, {0x8b, 0x4d, 0xfc, 0x33, 0xcd}, shimPromptInput, 0xe8},
#endif
    {0x62a60d, 5, {0xe8, 0x37, 0xd0, 0xdd, 0xff}, shimPickup, 0xe8},
    {0x632b69, 5, {0xe8, 0xb2, 0xfa, 0xff, 0xff}, shimFilter, 0xe8},
    {0x937243, 6, {0x8b, 0x15, 0x1c, 0xd6, 0x0e, 0x01}, shimSharp, 0xe8, 2},
    {0x949290, 6, {0x8b, 0x15, 0x1c, 0xd6, 0x0e, 0x01}, shimSharp, 0xe8, 2},
    {0x5e9ea0, 6, {0x55, 0x8b, 0xec, 0x83, 0xec, 0x68}, shimGrain},
    {0x6118de, 6, {0xdc, 0x0d, 0x70, 0x20, 0xb1, 0x00}, shimWater, 0xe8, 2},
    {0x6e0ace, 8, {0x6a, 0x5a, 0x53, 0xe8, 0x5a, 0xde, 0xd2, 0xff}, shimQuit},
    // Keep the shared loads at 967e3a and 967e5f intact. Negative axes jump
    // straight there. Replace only the positive and neutral branches together.
    {0x967e25, 21, {0x38,0x85,0xff,0xfa,0xff,0xff,0x7d,0x09,0x81,0x4e,0x14,0,0,0x20,0,0xeb,4,0xc6,0x46,8,0}, shimStickX, 0xe8},
    {0x967e4a, 21, {0x38,0x85,0xff,0xfa,0xff,0xff,0x7d,0x09,0x81,0x4e,0x14,0,0,0x80,0,0xeb,4,0xc6,0x46,9,0}, shimStickY, 0xe8},
    {0x744654, 5, {0xa1, 0xec, 0x6c, 0xc6, 0x00}, shimParentRow, 0xe9, 1},
    {0x744350, 5, {0xe8, 0x8d, 0xe5, 0xcb, 0xff}, shimParentSetup, 0xe8},
    {0x7446ef, 15, {0x8b, 0x04, 0x95, 0xd8, 0xb6, 0xc1, 0x00, 0x50, 0x8b, 0xcb, 0xe8, 0x77, 0xf4, 0xcb, 0xff},
     shimParentHint, 0xe9, 3},
    {0x74492e, 9, {0x83, 0xf8, 0x03, 0x0f, 0x87, 0x68, 0xff, 0xff, 0xff}, shimParentSelect},
    {0x7503be, 7, {0x0f, 0xbe, 0x46, 0x01, 0x83, 0xf8, 0x04}, shimDispatch},
    {0x6d5d05, 7, {0x81, 0x7e, 0x24, 0xe6, 0x00, 0x00, 0x00}, shimLogo},
    {0x402edc, 5, {0xe9, 0xff, 0xb8, 0x57, 0x00}, shimSystemVolume},
    {0x6cd3a7, 5, {0xe8, 0xc4, 0x5f, 0x34, 0x00}, shimMovieVolume, 0xe8},
    {0x97a734, 22, {0x8b,0x89,0x98,0xb8,0x27,0x01,0x85,0xc9,0x74,0x27,0x8b,0x01,0x8b,0x40,
                    0x08,0x8d,0x55,0xfc,0x52,0x51,0xff,0xd0}, shimCueActivity, 0xe8, 2},
    {0x97a7d4, 22, {0x8b,0x89,0x98,0xb8,0x27,0x01,0x85,0xc9,0x74,0x29,0x8b,0x11,0x8d,0x45,
                    0xfc,0x50,0x51,0x8b,0x4a,0x08,0xff,0xd1}, shimCueActivity, 0xe8, 2},
    {0x97a865, 12, {0x8b,0x01,0x8b,0x40,0x08,0x8d,0x55,0x08,0x52,0x51,0xff,0xd0}, shimCueStatus, 0xe8},
    {0x97af05, 12, {0x8b,0x01,0x8b,0x40,0x08,0x8d,0x55,0x08,0x52,0x51,0xff,0xd0}, shimCueStatus, 0xe8},
    {0x97b317, 22, {0x8b,0x46,0x08,0x85,0xc0,0x74,0x0f,0x8b,0x08,0x8b,0x51,0x0c,0x50,0xff,0xd2,
                    0xc7,0x46,0x08,0x00,0x00,0x00,0x00}, shimRetireCue, 0xe8},
    {0x97cf60, 5, {0xe8, 0x42, 0x80, 0xa8, 0xff}, shimAudioTick, 0xe8},
    {0x75334d, 5, {0xe8, 0x6f, 0x7a, 0xcb, 0xff}, shimKnife, 0xe8},
    {0x75706f, 7, {0x80, 0xba, 0xcb, 0x4f, 0, 0, 2}, shimArmor},
    {0x6882a1, 6, {0xdd, 0x05, 0xf0, 0x07, 0xb1, 0}, shimSensitivity, 0xe8, 2},
    {0x688318, 6, {0xdd, 0x05, 0xf0, 0x07, 0xb1, 0}, shimSensitivity, 0xe8, 2},
    {0x96a4f0, 6, {0x8b, 0x1d, 0x00, 0x2f, 0xc6, 0}, shimSprint, 0xe9, 2},
    {0x68b661, 5, {0xa1, 0x20, 0x30, 0xc6, 0}, shimFlip, 0xe9, 1},
    {0x40a08d, 5, {0xe9, 0x5e, 0x8e, 0x27, 0}, shimAim},
    {0x40ad94, 5, {0xe9, 0x07, 0x1c, 0x27, 0}, shimReload},
    {0x745032, 5, {0xe8, 0x93, 0xc3, 0xcb, 0xff}, shimVideoRows, 0xe8},
    {0x7459ce, 15, {0x8b, 0x04, 0x95, 0x18, 0xb7, 0xc1, 0, 0x50, 0x8b, 0xcf, 0xe8, 0x98, 0xe1, 0xcb, 0xff},
     shimVideoHint, 0xe9, 3},
    {0x745f88, 6, {0x8a, 0x86, 0x60, 0x01, 0, 0}, shimVideoSelection},
    {0x7463c8, 7, {0x0f, 0xbe, 0x4f, 2, 0x83, 0xf9, 9}, shimVideoChoice},
    {0x74f798, 5, {0xe8, 0x45, 0x31, 0xcb, 0xff}, shimControlSetup, 0xe8},
    {0x74fb24, 5, {0xa1, 0xec, 0x6c, 0xc6, 0}, shimControlRows, 0xe9, 1},
    {0x74fc35, 8, {0x51, 0x8b, 0xcf, 0xe8, 0x38, 0x3f, 0xcb, 0xff}, shimControlHint},
    {0x74fe1e, 6, {0x8a, 0x90, 0x60, 0x01, 0, 0}, shimControlAdjust},
    {0x94b756, 5, {0xa3, 0x34, 0xdd, 0x0b, 1}, shimStartInterval, 0xe8, 1},
    {0x94b810, 5, {0xa3, 0x30, 0xcb, 0x0e, 1}, shimStartWindow, 0xe9, 1},
    {0x40ec7d, 5, {0xe9, 0x9e, 0xb6, 0x52, 0}, shimDisplayReset},
    {0x93a243, 6, {0xff, 0x15, 0xb4, 0x0b, 0x71, 1}, shimMoveWindow, 0xe8, 2},
    {0x405592, 5, {0xe9, 0x19, 0x34, 0x31, 0x00}, reinterpret_cast<Shim>(initGameLanguage)},
    {0x65510a, 5, {0xe8, 0xcc, 0x2e, 0xdb, 0xff}, updateGameLanguage, 0xe8},
    {0x401f78, 5, {0xe9, 0x13, 0x47, 0x31, 0x00}, reinterpret_cast<Shim>(setMessageLanguage)},
    {0x403b75, 5, {0xe9, 0x76, 0x19, 0x02, 0x00}, reinterpret_cast<Shim>(lookupGameLanguage)},
    {0x4036d4, 5, {0xe9, 0xc7, 0x6d, 0x53, 0x00}, reinterpret_cast<Shim>(setNativeSubtitles)},
    {0x4088c3, 5, {0xe9, 0xb8, 0x1b, 0x2a, 0x00}, reinterpret_cast<Shim>(resourceLanguage)},
    {0x6d7ef3, 5, {0xe8, 0xf0, 0x39, 0xd3, 0xff}, reinterpret_cast<Shim>(loadLanguageTexture), 0xe8},
    {0x6d8026, 5, {0xe8, 0xbd, 0x38, 0xd3, 0xff}, reinterpret_cast<Shim>(loadLanguageTexture), 0xe8},
    {0x6d8379, 5, {0xe8, 0x6a, 0x35, 0xd3, 0xff}, reinterpret_cast<Shim>(loadLanguageTexture), 0xe8},
};

struct Edit {
    BYTE* target;
    unsigned length;
    Instruction expected, desired;
    DWORD protection;
};

uintptr_t gameAddress(DWORD value)
{
    return reinterpret_cast<uintptr_t>(address(value));
}

void setAddresses()
{
    extrasPickupOriginal = gameAddress(0x407649);
    extrasFilterOriginal = gameAddress(0x632620);
    extrasSharpBuffer = gameAddress(0x10ed620);
    extrasOriginalBuffer = gameAddress(0x10ed61c);
    extrasAfterGrain = gameAddress(0x5e9ea6);
    extrasWaterScale = gameAddress(0xb10080);
    extrasOriginalWater = gameAddress(0xb12070);
    extrasQuitOriginal = gameAddress(0x40e930);
    extrasAfterQuit = gameAddress(0x6e0ad6);
    extrasMenuSlot = gameAddress(menuAddress);
    extrasAfterParentRow = gameAddress(0x744659);
    extrasStockHints = gameAddress(0xc1b6d8);
    extrasFindString = gameAddress(0x403b75);
    extrasAfterHint = gameAddress(0x7446fe);
    extrasStockSelect = gameAddress(0x744937);
    extrasParentContinue = gameAddress(0x74498d);
    extrasParentReturn = gameAddress(0x74489f);
    extrasAfterPage = gameAddress(0x7503fb);
    extrasStockPage = gameAddress(0x7503c5);
    extrasParentSetup = gameAddress(0x4028e2);
    extrasAfterLogoCompare = gameAddress(0x6d5d0c);
    extrasSkipLogo = gameAddress(0x6d5d17);
    extrasAudioTickOriginal = gameAddress(0x404fa7);
    afterArmor = gameAddress(0x757076);
    extrasQuitOriginalSound = gameAddress(0x40adc1);
    skipArmor = gameAddress(0x7570c9);
    afterFlip = gameAddress(0x68b666);
    rotateInventory = gameAddress(0x68b69d);
    flipInput = gameAddress(0xc63020);
    afterSprint = gameAddress(0x96a4f6);
    sprintHeld = gameAddress(0xc62f08);
    afterVideoHint = gameAddress(0x7459dd);
    afterVideoSelection = gameAddress(0x745f8e);
    afterVideoChoice = gameAddress(0x7463cf);
    videoBack = gameAddress(0x746912);
    afterControlRows = gameAddress(0x74fb29);
    afterControlHint = gameAddress(0x74fc3d);
    afterControlAdjust = gameAddress(0x74fe24);
    controlEnd = gameAddress(0x750083);
    presentInterval = gameAddress(0x10bdd34);
    startupWindow = gameAddress(0x10ecb30);
    afterStartupWindow = gameAddress(0x94b815);
}
}

extern "C" void __thiscall nativeVideoRows(BYTE* menu, const char*, const char*, float y, int enabled, int arrows)
{
    using Row = void (__thiscall*)(BYTE*, const char*, const char*, float, int, int);
    const auto draw = function<Row>(0x4013ca);
    const auto& labels = nativeOptionLabels(language());
    draw(menu, labels.displayMode, labels.modes[displayMode(global<BYTE>(0xc2b7aa) != 0)], y, enabled, arrows);
    const auto& states = extraLabels(language());
    draw(menu, labels.vsync, vsyncEnabled() ? states.on : states.off, y, enabled, arrows);
}

extern "C" const char* nativeVideoHint(BYTE* strings, unsigned row)
{
    if (row == 1 || row == 2)
        return nativeOptionLabels(language()).videoHints[row - 1];
    const unsigned original = row > 2 ? row - 1 : row;
    const auto* hints = reinterpret_cast<const char* const*>(address(0xc1b718));
    return function<const char* (__thiscall*)(BYTE*, const char*)>(0x403b75)(strings, hints[original]);
}

extern "C" void __cdecl nativeVideoAdjust(unsigned row, BYTE* fullscreen)
{
    if (global<DWORD>(0xc7a02c) == 0) {
        changeVideoOption(row);
        *fullscreen = global<BYTE>(0xc2b7aa);
    }
}

extern "C" void nativeControlRows()
{
    BYTE* menu = global<BYTE*>(menuAddress);
    if (!menu)
        return;
    stockControlRows = field<unsigned>(menu, 0x16c);
    const auto& text = nativeOptionLabels(language());
    const auto& states = extraLabels(language());
    using Row = void (__thiscall*)(BYTE*, const char*, const char*, float, int, int);
    const auto draw = function<Row>(0x4013ca);
    char percent[8];
    std::snprintf(percent, sizeof percent, "%d%%", controllerSensitivity());
    draw(menu, text.controls[0], percent, 0.f, 1, 1);
    const LONG mask = settingsMask();
    for (unsigned i = 1; i < std::size(text.controls); ++i)
        draw(menu, text.controls[i], mask & (1L << (extrasCount + i - 1)) ? states.on : states.off, 0.f, 1, 1);
    function<void (__thiscall*)(BYTE*)>(0x40c80b)(menu);
}

#ifdef ELP_PS_PROMPTS
extern "C" const char* nativeControllerName()
{
    return psControllerText(language(), false);
}
#endif

extern "C" const char* nativeControlHint(BYTE* strings, unsigned row, const char* nativeKey)
{
    const auto& text = nativeOptionLabels(language());
#ifdef ELP_PS_PROMPTS
    if (row == 2) {
        if (const char* label = psControllerText(language(), true))
            return label;
    }
    if (row == stockControlRows + 2 && psActive())
        return psControlHelp(language());
#endif
    if (row >= stockControlRows && row - stockControlRows < std::size(text.controls))
        return text.controlHints[row - stockControlRows];
    const char* hint = function<const char* (__thiscall*)(BYTE*, const char*)>(0x403b75)(strings, nativeKey);
    return hint ? hint : "";
}

extern "C" int nativeControlAdjust(BYTE* menu)
{
    const unsigned row = field<unsigned>(menu, selectedOffset);
    if (row < stockControlRows || row >= stockControlRows + 4)
        return 0;
    if (global<WORD>(optionsStateAddress) != 0x0101)
        return 1;
    const unsigned option = row - stockControlRows;
    const DWORD pressed = global<DWORD>(inputPressed);
    const DWORD direction = pressed & (left | right);
    if (option == 0) {
        if (direction == left || direction == right) {
            if (setControllerSensitivity(controllerSensitivity() + (direction == right ? 10 : -10)))
                sound(0x35);
        }
    } else {
        const unsigned setting = extrasCount + option - 1;
        if (direction == left || direction == right)
            setEnabled(setting, direction == right);
        else if (!direction && (pressed & confirm))
            setEnabled(setting, !(settingsMask() & (1L << setting)));
    }
    return 1;
}

extern "C" void extrasAppendRow()
{
    BYTE* menu = global<BYTE*>(menuAddress);
    if (!menu || field<unsigned>(menu, 0x16c) != extrasRow)
        return;
    const auto append = function<void (__thiscall*)(BYTE*, const char*, int)>(0x407851);
    append(menu, extraLabels(language()).title, 1);
    append(menu, soundLabels(language()).title, 1);
    append(menu, languageLabels(language()).title, 1);
}

extern "C" const char* extrasEntranceHint(unsigned row)
{
    if (row == languageRow)
        return languageLabels(language()).entranceHint;
    return row == soundRow ? soundLabels(language()).entranceHint : extraLabels(language()).entranceHint;
}

extern "C" void extrasEnter(unsigned row)
{
    BYTE* menu = global<BYTE*>(menuAddress);
    if (!menu)
        return;
    function<void (__thiscall*)(BYTE*, int, int)>(0x40ce9b)(address(0xc59788), 255, 42);
    field<unsigned>(menu, selectedOffset) = 0;
    field<unsigned>(menu, scrollOffset) = 0;
    field<float>(menu, repeatOffset) = 0;
    const BYTE page = row == languageRow ? languagePage : row == soundRow ? soundPage : extrasPage;
    global<WORD>(optionsStateAddress) = static_cast<WORD>((page << 8) | 1);
    firstFrame = true;
    saveFailed = false;
    if (page == languagePage)
        languageChoice = languageIndex(language());
    sound(0x34);
    logEvent("Native Options > ", page == languagePage ? "Languages opened" :
                                 page == soundPage ? "Sound opened" : "Extras opened");
}

extern "C" void extrasFrame(BYTE* state)
{
    BYTE* menu = global<BYTE*>(menuAddress);
    if (!menu)
        return;
    const bool isSound = state[1] == soundPage;
    const bool isLanguage = state[1] == languagePage;
    const bool dynamic = isSound && dynamicVolumeEnabled();
    const unsigned rows = isLanguage ? 2 : isSound ? dynamic ? 1 : volumeCount + 1 : extrasCount;
    const ExtraLabels& text = extraLabels(language());
    const SoundLabels& audio = soundLabels(language());
    const LanguageLabels& languages = languageLabels(language());
    using Setup = void (__thiscall*)(BYTE*, int, int, int, int, int, int);
    function<Setup>(0x4028e2)(menu, 120, 1, 640, 5, 20, 7);
    centered(menu, isLanguage ? languages.title : isSound ? audio.title : text.title, 39.f, .53f);

    const LONG mask = settingsMask();
    using Row = void (__thiscall*)(BYTE*, const char*, const char*, float, int, int);
    const auto row = function<Row>(0x4013ca);
    char levels[volumeCount][5]{};
    if (isLanguage) {
        row(menu, languages.language, languages.names[languageChoice], 0.f, 1, 1);
        row(menu, languages.subtitles, subtitlesEnabled() ? text.on : text.off, 0.f, 1, 1);
    } else if (isSound) {
        if (!dynamic) {
            for (unsigned i = 0; i < volumeCount; ++i) {
                std::snprintf(levels[i], sizeof levels[i], "%d%%", volumeOption(i));
                row(menu, audio.names[i], levels[i], 0.f, 1, 1);
            }
        }
        row(menu, audio.dynamic, dynamic ? text.on : text.off, 0.f, 1, 1);
    } else {
        for (unsigned i = 0; i < extrasCount; ++i)
            row(menu, text.names[i], mask & (1L << i) ? text.on : text.off, 0.f, 1, 1);
    }

    const unsigned selection = selected(menu, rows);
    const char* hint = isSound ? dynamic || selection == volumeCount ? audio.dynamicHint : audio.hints[selection]
                               : text.hints[selection];
    if (isLanguage) {
        hint = selection ? languages.subtitlesHint
                         : languageAtTitle() ? languages.titleLanguageHint : languages.languageHint;
        if (!selection && languageChangeFailed())
            hint = languages.loadError;
    }
    if (saveFailed)
        hint = text.saveError;
    function<void (__thiscall*)(BYTE*, const char*)>(subtitleAddress)(menu, hint);
    if (!isSound && !isLanguage)
        function<void (__thiscall*)(BYTE*)>(0x40c80b)(menu);
    // The native footer updates the selected row and converts mouse clicks to menu input.
    function<void (__thiscall*)(BYTE*, int, int)>(0x40aa2e)(menu, 1, 0);
    if (firstFrame) {
        firstFrame = false;
        return;
    }
    using Back = int (__cdecl*)(DWORD, DWORD, DWORD, DWORD);
    if (function<Back>(0x4065c3)(0x40000000, 0, 0x40000000, 0x2000)) {
        reinterpret_cast<void (__cdecl*)(BYTE*)>(address(0x740320))(state);
        const unsigned parentRow = isLanguage ? languageRow : isSound ? soundRow : extrasRow;
        global<DWORD>(parentSelectionAddress) = parentRow;
        field<unsigned>(menu, selectedOffset) = parentRow;
        field<unsigned>(menu, scrollOffset) = 0;
        return;
    }

    const DWORD pressed = global<DWORD>(inputPressed);
    if (pressed & up)
        function<void (__thiscall*)(BYTE*)>(0x409b10)(menu);
    else if (pressed & down)
        function<void (__thiscall*)(BYTE*)>(0x4048a9)(menu);
    if (pressed & (up | down))
        return;

    const unsigned current = selected(menu, rows);
    const DWORD direction = (pressed | global<DWORD>(inputRepeated)) & (left | right);
    if (isLanguage) {
        const DWORD step = pressed & (left | right);
        if (current == 0) {
            if (step == left || step == right) {
                const unsigned count = gameLanguages.size();
                languageChoice = (languageChoice + (step == right ? 1 : count - 1)) % count;
                sound(0x35);
            } else if (!step && (pressed & confirm)) {
                const BYTE next = gameLanguages[languageChoice];
                requestGameLanguage(next);
                // A title reload tears down the current sound bank after Present.
                if (!languageAtTitle() || next == language())
                    sound(0x35);
            }
        } else if (step == left || step == right || (!step && (pressed & confirm))) {
            const bool enabled = step ? step == right : !subtitlesEnabled();
            if (enabled != subtitlesEnabled()) {
                saveFailed = !saveSubtitles(enabled);
                if (!saveFailed)
                    sound(0x35);
            }
        }
        return;
    }
    if (isSound) {
        if (dynamic || current == volumeCount) {
            if (direction == left || direction == right || (!direction && (pressed & confirm))) {
                const bool enabled = direction ? direction == right : !dynamic;
                if (enabled != dynamic) {
                    saveFailed = !saveDynamicVolume(enabled);
                    if (!saveFailed) {
                        field<unsigned>(menu, selectedOffset) = enabled ? 0 : volumeCount;
                        sound(0x35);
                    }
                }
            }
        } else {
            const DWORD step = pressed & (left | right);
            if (step == left || step == right) {
                const int level = volumeOption(current);
                const int next = std::clamp(level + (step == right ? 5 : -5), 0, 100);
                if (next != level)
                    saveFailed = !saveVolumeOption(current, next);
            }
        }
        return;
    }
    if (direction == left || direction == right)
        setEnabled(current, direction == right);
    else if (!direction && (pressed & confirm))
        setEnabled(current, (mask & (1L << current)) == 0);
}

bool prepareStartupGraphics(BYTE* image)
{
    return startup::prepare(image);
}

bool installExtras(BYTE* image, const wchar_t* ini, HANDLE status)
{
    gameImage = image;
    if (std::wcslen(ini) >= std::size(iniPath))
        return false;
    std::wcscpy(iniPath, ini);
    std::wcscpy(eventPath, ini);
    wchar_t* filename = std::wcsrchr(eventPath, L'\\');
    if (!filename || static_cast<size_t>(filename + 1 - eventPath) + std::size(L"re4_tweaks-compat.log") >
                         std::size(eventPath))
        return false;
    std::wcscpy(filename + 1, L"re4_tweaks-compat.log");

    std::array<Edit, std::size(hooks)> edits{};
    for (size_t i = 0; i < edits.size(); ++i) {
        const Hook& hook = hooks[i];
        Edit& edit = edits[i];
        edit.target = address(hook.site);
        edit.length = hook.length;
        edit.expected = hook.expected;
        if (hook.absoluteOperand) {
            DWORD operand;
            std::memcpy(&operand, edit.expected.data() + hook.absoluteOperand, sizeof(operand));
            operand = static_cast<DWORD>(gameAddress(operand));
            std::memcpy(edit.expected.data() + hook.absoluteOperand, &operand, sizeof(operand));
        }
        edit.desired.fill(0x90);
        edit.desired[0] = hook.opcode;
        const DWORD relative = reinterpret_cast<DWORD>(hook.handler) - reinterpret_cast<DWORD>(edit.target + 5);
        std::memcpy(edit.desired.data() + 1, &relative, sizeof(relative));
    }
    for (const Edit& edit : edits) {
        if (std::memcmp(edit.target, edit.expected.data(), edit.length) != 0) {
            writeLog(status, "Skipped: an expected Extras instruction has changed.\r\n");
            return false;
        }
    }

    LONG mask = 0;
    for (unsigned i = 0; i < std::size(extrasSettings); ++i) {
        const Setting& setting = extrasSettings[i];
        wchar_t value[12];
        GetPrivateProfileStringW(setting.section, setting.key, setting.defaultEnabled ? L"true" : L"false",
                                 value, std::size(value), iniPath);
        if (_wcsicmp(value, L"true") == 0 || std::wcscmp(value, L"1") == 0)
            mask |= 1L << i;
    }
    if (global<double>(0xb10080) != 2.0 || global<double>(0xb12070) != .25) {
        writeLog(status, "Skipped: the water effect constants have changed.\r\n");
        return false;
    }
    setAddresses();
    initVolumeOptions(image, iniPath);
    initNativeOptions(image, iniPath);
    initLanguageOptions(image, iniPath);
#ifdef ELP_PS_PROMPTS
    initPrompts(image, iniPath);
#ifdef ELP_PS_HID
    initPlayStationHID(image, iniPath);
#endif
#endif
    InterlockedExchange(&extrasMask, mask);

    size_t writable = 0;
    while (writable < edits.size()) {
        Edit& edit = edits[writable];
        if (!VirtualProtect(edit.target, edit.length, PAGE_EXECUTE_READWRITE, &edit.protection))
            break;
        ++writable;
    }
    const bool ready = writable == edits.size();
    if (ready) {
        for (const Edit& edit : edits) {
            std::memcpy(edit.target, edit.desired.data(), edit.length);
            FlushInstructionCache(GetCurrentProcess(), edit.target, edit.length);
        }
    }
    while (writable > 0) {
        const Edit& edit = edits[--writable];
        DWORD unused;
        VirtualProtect(edit.target, edit.length, edit.protection, &unused);
    }
    if (!ready) {
        writeLog(status, "Skipped: an Extras code page could not be made writable.\r\n");
        return false;
    }
    for (unsigned i = 0; i < std::size(extrasSettings); ++i) {
        writeLog(status, mask & (1L << i) ? "Enabled " : "Disabled ");
        writeLog(status, extrasSettings[i].name);
        writeLog(status, "\r\n");
    }
#ifdef ELP_PS_PROMPTS
    writeLog(status, "PlayStation prompt support installed.\r\n");
#ifdef ELP_PS_HID
    writeLog(status, "PlayStation HID preview installed.\r\n");
#endif
#endif
    writeLog(status, "Native Options > Extras, Sound and Languages installed.\r\n");
    return true;
}
