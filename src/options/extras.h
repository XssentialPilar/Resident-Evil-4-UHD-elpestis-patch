#pragma once
#include <windows.h>
#include <array>

enum class Option {
    PickupTransparency,
    BrokenFilter,
    SharperImage,
    FilmGrain,
    Water,
    FastQuit,
    ExtraDeadzone,
    IntroLogos,
    GameCubeKnife,
    QuietArmor,
    SprintToggle,
    ReloadWithoutAim,
    KeyboardFlip,
    Count,
};

struct Setting {
    const wchar_t* section;
    const wchar_t* key;
    const char* name;
    bool defaultEnabled;
};

inline constexpr Setting extrasSettings[] = {
    {L"DISPLAY", L"RestorePickupTransparency", "RestorePickupTransparency", true},
    {L"DISPLAY", L"DisableBrokenFilter03", "DisableBrokenFilter03", true},
    {L"DISPLAY", L"FixBlurryImage", "FixBlurryImage", true},
    {L"DISPLAY", L"DisableFilmGrain", "DisableFilmGrain", false},
    {L"DISPLAY", L"ImproveWater", "ImproveWater", true},
    {L"MISC", L"SpeedUpQuitGame", "SpeedUpQuitGame", true},
    {L"CONTROLLER", L"RemoveExtraXinputDeadzone", "RemoveExtraXinputDeadzone", false},
    {L"MISC", L"SkipIntroLogos", "SkipIntroLogos", false},
    {L"AUDIO", L"RestoreGCSoundEffects", "RestoreGCSoundEffects", false},
    {L"AUDIO", L"SilenceArmoredAshley", "SilenceArmoredAshley", false},
    {L"GAMEPLAY", L"UseSprintToggle", "UseSprintToggle", false},
    {L"GAMEPLAY", L"ReloadWithoutAim", "ReloadWithoutAim", false},
    {L"KEYBOARD", L"KeyboardItemFlip", "KeyboardItemFlip", false},
};

inline constexpr unsigned extrasCount = static_cast<unsigned>(Option::SprintToggle);
static_assert(std::size(extrasSettings) == static_cast<unsigned>(Option::Count));

struct ExtraLabels {
    const char* title;
    const char* entranceHint;
    const char* on;
    const char* off;
    const char* saveError;
    const char* controls;
    const char* names[extrasCount];
    const char* hints[extrasCount];
};

const ExtraLabels& extraLabels(unsigned language);
constexpr unsigned volumeCount = 4;
struct SoundLabels {
    const char* title;
    const char* entranceHint;
    const char* names[volumeCount];
    const char* hints[volumeCount];
    const char* dynamic;
    const char* dynamicHint;
};
const SoundLabels& soundLabels(unsigned language);

struct NativeOptionLabels {
    const char* displayMode;
    const char* modes[3];
    const char* vsync;
    const char* videoHints[2];
    const char* controls[4];
    const char* controlHints[4];
};
const NativeOptionLabels& nativeOptionLabels(unsigned language);

void initVolumeOptions(BYTE* image, const wchar_t* ini);
int volumeOption(unsigned index);
bool saveVolumeOption(unsigned index, int value);
bool dynamicVolumeEnabled();
bool saveDynamicVolume(bool enabled);

extern "C" void __cdecl setSystemVolume(int flags, short volume);
extern "C" void __cdecl setMovieVolume(void* movie, int volume);
extern "C" void __cdecl updateDynamicVolume();
bool installExtras(BYTE* image, const wchar_t* ini, HANDLE log);
