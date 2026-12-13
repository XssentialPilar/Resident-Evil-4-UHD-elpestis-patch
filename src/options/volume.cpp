// Volume controls adapted from re4_tweaks 1.9.1. See ../../licenses/re4_tweaks.txt.
#include "extras.h"
#include "volume-mix.h"
#include <algorithm>
#include <atomic>
#include <cwchar>

namespace {
constexpr DWORD gameBase = 0x400000;
constexpr DWORD volumeFields = 0x123f904;
constexpr DWORD streamTable = 0x127b6b8;
constexpr DWORD effectTable = 0x1278c50;
constexpr DWORD cueTable = 0x127b890;
constexpr unsigned master = 0, music = 1, effects = 2, cutscenes = 3;
constexpr const wchar_t* keys[]{L"VolumeMaster", L"VolumeBGM", L"VolumeSE", L"VolumeCutscene"};
constexpr unsigned busOptions[]{music, effects, music, cutscenes};
constexpr int uninitialized = -32769;

BYTE* image;
const wchar_t* iniPath;
std::atomic<int> volume[volumeCount];
std::atomic<int> authored[volumeCount];
std::atomic<bool> dynamicVolume;
std::atomic<float> mixGain[volumeCount];
DynamicMix mix;
DWORD lastUpdate, lastShot, lastDialogue;

template <typename T>
T game(DWORD location)
{
    return reinterpret_cast<T>(image + (location - gameBase));
}

bool applyVolume(unsigned flags)
{
    auto* fields = game<short*>(volumeFields);
    const bool dynamic = dynamicVolume.load();
    const float general = volume[master].load() * .01f * (dynamic ? mixGain[master].load() : 1.f);
    bool changed = false;
    for (unsigned bus = 0; bus < volumeCount; ++bus) {
        if (!(flags & (4U << bus)))
            continue;

        int nativeLevel = authored[bus].load();
        if (nativeLevel == uninitialized) {
            const int current = fields[bus];
            if (authored[bus].compare_exchange_strong(nativeLevel, current))
                nativeLevel = current;
        }
        const unsigned option = busOptions[bus];
        const float scale = dynamic ? mixGain[option].load() : volume[option].load() * .01f;
        const auto scaled = static_cast<short>(std::lround(nativeLevel * general * scale));
        if (scaled != fields[bus]) {
            fields[bus] = scaled;
            changed = true;
        }
    }
    return changed;
}

void refresh()
{
    if (applyVolume(0x3c))
        game<void (__cdecl*)()>(0x401938)();
}

void startAdaptiveMix()
{
    mix = {};
    for (unsigned i = 1; i < volumeCount; ++i)
        mix.gains[i] = volumeOption(i) * .01f;
    for (unsigned i = 0; i < volumeCount; ++i)
        mixGain[i].store(mix.gains[i]);
    lastUpdate = GetTickCount();
    lastShot = lastDialogue = 0;
}

template <typename T>
T read(const BYTE* object, unsigned offset)
{
    return *reinterpret_cast<const T*>(object + offset);
}

bool cueActive(unsigned index, unsigned type)
{
    if (index >= 96)
        return false;
    const auto* cue = game<const BYTE*>(cueTable) + index * 24;
    return read<DWORD>(cue, 0xc) == 1 && read<void*>(cue, 8) &&
           read<WORD>(cue, 0x10) == type;
}

bool dialoguePlaying()
{
    const auto* streams = game<const BYTE*>(streamTable);
    for (unsigned i = 0; i < 4; ++i, streams += 0x5c) {
        if (read<DWORD>(streams, 0xc) == 1 && read<DWORD>(streams, 0x50) == 4 &&
            cueActive(read<DWORD>(streams, 0), 4))
            return true;
    }
    return false;
}

float effectPower()
{
    const auto* sound = game<const BYTE*>(effectTable);
    float power = 0;
    for (unsigned i = 0; i < 64; ++i, sound += 0x8c) {
        const WORD state = read<WORD>(sound, 0x24);
        if (!state || (state & 8) || read<DWORD>(sound, 0xc) != 1 ||
            !cueActive(read<DWORD>(sound, 0), read<WORD>(sound, 0x14)))
            continue;

        // The native spatial level has already accounted for the source path.
        // Sample it before mixer gain so the controller has no feedback loop.
        const int spatial = std::clamp<int>(read<short>(sound, 0x5c), 0, 127 * 256);
        const int local = std::clamp<int>(read<signed char>(sound, 0x6d), 0, 127);
        const float gain = spatial * local * (1.f / (127 * 256 * 127));
        power += gain * gain;
    }
    return power;
}
}

namespace {
// XACT cues have no AddRef. Protect each slot until GetState returns. Detach
// under the same lock, then call Destroy outside it so callbacks can reenter.
SRWLOCK cueLocks[96]{};
constexpr unsigned cueStride = 24;
struct CueMethods {
    void* prefix[2];
    HRESULT (WINAPI *state)(void*, DWORD*);
    HRESULT (WINAPI *destroy)(void*);
};

HRESULT readCueState(DWORD index, void* expected, DWORD* output)
{
    if (index >= std::size(cueLocks)) return E_FAIL;
    auto* owner = game<void* volatile*>(cueTable + index * cueStride + 8);
    auto* lock = &cueLocks[index];
    AcquireSRWLockExclusive(lock);
    HRESULT result = E_FAIL;
    void* object = *owner;
    if (!object || (expected && expected != object)) {
        // An activity check treats an empty slot as inactive. A stale status
        // check must not return -1 or STOPPED for a newly allocated cue: the
        // caller would immediately destroy the successor by its slot number.
        if (!expected || object) {
            *output = 0;
            result = S_OK;
        }
    } else {
        auto* methods = *static_cast<CueMethods**>(object);
        if (methods && methods->state) result = methods->state(object, output);
        else InterlockedCompareExchangePointer(owner, nullptr, object);
    }
    ReleaseSRWLockExclusive(lock);
    return result;
}
}

extern "C" HRESULT __cdecl queryCueStatus(void* object, DWORD* indexAndState)
{
    if (!object || !indexAndState) return E_FAIL;
    return readCueState(*indexAndState, object, indexAndState);
}

extern "C" HRESULT __cdecl queryCueActivity(DWORD offset, DWORD* output)
{
    if (offset % cueStride || !output) return E_FAIL;
    return readCueState(offset / cueStride, nullptr, output);
}

extern "C" void __cdecl retireCue(BYTE* slot)
{
    const auto offset = reinterpret_cast<uintptr_t>(slot) - game<uintptr_t>(cueTable);
    if (offset >= std::size(cueLocks) * cueStride || offset % cueStride) return;
    auto* lock = &cueLocks[offset / cueStride];
    AcquireSRWLockExclusive(lock);
    void* object = InterlockedExchangePointer(reinterpret_cast<void* volatile*>(slot + 8), nullptr);
    ReleaseSRWLockExclusive(lock);
    if (!object) return;
    auto* methods = *static_cast<CueMethods**>(object);
    if (methods && methods->destroy) methods->destroy(object);
}

void initVolumeOptions(BYTE* executable, const wchar_t* settingsPath)
{
    image = executable;
    iniPath = settingsPath;
    for (unsigned i = 0; i < volumeCount; ++i) {
        const int level = static_cast<int>(GetPrivateProfileIntW(L"AUDIO", keys[i], 100, iniPath));
        volume[i].store(std::clamp(level, 0, 100));
        authored[i].store(uninitialized);
    }
    startAdaptiveMix();
    dynamicVolume.store(GetPrivateProfileIntW(L"AUDIO", L"DynamicVolume", 0, iniPath) == 1);
}

int volumeOption(unsigned index)
{
    return volume[index].load();
}

bool saveVolumeOption(unsigned index, int value)
{
    if (volumeOption(index) == value)
        return true;

    wchar_t text[4];
    std::swprintf(text, std::size(text), L"%d", value);
    if (!WritePrivateProfileStringW(L"AUDIO", keys[index], text, iniPath))
        return false;

    volume[index].store(value);
    refresh();
    return true;
}

bool dynamicVolumeEnabled()
{
    return dynamicVolume.load();
}

bool saveDynamicVolume(bool enabled)
{
    if (!WritePrivateProfileStringW(L"AUDIO", L"DynamicVolume", enabled ? L"1" : L"0", iniPath))
        return false;
    if (enabled)
        startAdaptiveMix();
    dynamicVolume.store(enabled);
    refresh();
    return true;
}

extern "C" void __cdecl updateDynamicVolume()
{
    if (!dynamicVolume.load())
        return;
    const DWORD now = GetTickCount();
    const DWORD elapsed = now - lastUpdate;
    if (elapsed < 20)
        return;
    lastUpdate = now;

    constexpr DWORD activeGunfire = 0x00800000;
    constexpr DWORD movies = 0x14000000;
    constexpr DWORD scene = 0x00001000;
    constexpr DWORD dangerOrGrab = 0x00028000;
    const auto* work = *game<const BYTE* const*>(0xc06f3c);
    const bool inGame = work && read<BYTE>(work, 0x20) == 3;
    const DWORD status = work ? read<DWORD>(work, 0x501c) : 0;
    const DWORD player = inGame ? read<DWORD>(work, 0x5020) : 0;
    if (inGame && ((status & activeGunfire) || (player & dangerOrGrab)))
        lastShot = now;
    if (dialoguePlaying() || (status & movies))
        lastDialogue = now;

    const float seconds = std::min<DWORD>(elapsed, 60) * .001f;
    mix.update(seconds, inGame ? effectPower() : 0.f, lastShot && now - lastShot < 380,
               inGame && (status & scene), lastDialogue && now - lastDialogue < 420);
    for (unsigned i = 0; i < volumeCount; ++i)
        mixGain[i].store(mix.gains[i]);
    refresh();
}

extern "C" void __cdecl setSystemVolume(int flags, short level)
{
    game<void (__cdecl*)(int, short)>(0x97e7e0)(flags, level);
    for (unsigned bus = 0; bus < volumeCount; ++bus) {
        if (flags & (4 << bus))
            authored[bus].store(static_cast<short>(level * 256));
    }
    applyVolume(flags);
}

extern "C" void __cdecl setMovieVolume(void* movie, int level)
{
    const int combined = volume[master].load() * (dynamicVolume.load() ? 100 : volume[cutscenes].load());
    const int scaled = combined == 0 ? -960 : std::max(-960, level * 10000 / combined);
    game<void (__cdecl*)(void*, int)>(0xa13370)(movie, scaled);
}
