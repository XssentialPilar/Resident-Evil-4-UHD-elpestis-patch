#include "language-options.h"
#include <algorithm>
#include <cstdio>
#include <cstring>
#include <cwchar>

namespace {
constexpr DWORD systemSaveAddress = 0xc06f40;
constexpr DWORD gameWorkAddress = 0xc06f3c;
constexpr DWORD optionsOpenAddress = 0xc79a99;
constexpr DWORD optionsStateAddress = 0xc7987c;
constexpr DWORD messagesAddress = 0xc17830;
constexpr DWORD dictionaryAddress = 0xc5016c;
constexpr DWORD subtitleAddress = 0xc2b7ab;
constexpr BYTE noLanguage = 0xff;
constexpr wchar_t section[] = L"LANGUAGE";
constexpr wchar_t localeKey[] = L"GameLanguage";
constexpr wchar_t subtitlesKey[] = L"Subtitles";

struct ResourceNames {
    const wchar_t* region;
    const wchar_t* dictionary;
    const char* fontSuffix;
};
constexpr ResourceNames resources[]{
    {L"jpn", L"JAPANESE", "j"}, {L"eng", L"ENGLISH", "p"}, {L"eng", L"ENGLISH", "p"},
    {L"ger", L"GERMAN", "p"}, {L"fra", L"FRENCH", "p"}, {L"esp", L"SPANISH", "p"},
    {L"cht", L"CHINESE_T", "zh-tw"}, {L"chs", L"CHINESE_S", "zh-cn"}, {L"ita", L"ITALIAN", "p"},
};
struct Dictionary {
    void* index;
    void* buffer;
};

BYTE* gameImage;
const wchar_t* iniPath;
wchar_t dataDirectory[MAX_PATH];
Dictionary dictionaries[std::size(resources)]{};
BYTE savedLanguage = noLanguage;
BYTE pendingLanguage = noLanguage;
BYTE lastOptionLanguage = noLanguage;
int savedSubtitles = -1;
bool failed, initializedSubtitles;

template <typename T = BYTE*>
T at(DWORD address)
{
    return reinterpret_cast<T>(gameImage + address - 0x400000);
}

template <typename T>
T& slot(DWORD address)
{
    return *at<T*>(address);
}

BYTE& nativeLanguage()
{
    return slot<BYTE*>(systemSaveAddress)[8];
}

int readDigit(const wchar_t* key)
{
    wchar_t value[4]{};
    return GetPrivateProfileStringW(section, key, L"", value, std::size(value), iniPath) == 1 &&
                   value[0] >= L'0' && value[0] <= L'9'
               ? value[0] - L'0' : -1;
}

bool saveDigit(const wchar_t* key, unsigned digit)
{
    const wchar_t value[]{static_cast<wchar_t>(L'0' + digit), L'\0'};
    return WritePrivateProfileStringW(section, key, value, iniPath) != FALSE;
}

bool available(const wchar_t* path, bool packed = false)
{
    wchar_t full[MAX_PATH];
    const int size = std::swprintf(full, std::size(full), L"%ls%ls%ls",
                                   dataDirectory, path, packed ? L".lfs" : L"");
    if (size < 0 || size >= static_cast<int>(std::size(full)))
        return false;
    const DWORD attributes = GetFileAttributesW(full);
    return attributes != INVALID_FILE_ATTRIBUTES && !(attributes & FILE_ATTRIBUTE_DIRECTORY);
}

bool hasLocaleResources(BYTE id)
{
    const auto& names = resources[id];
    wchar_t path[64];
    std::swprintf(path, std::size(path), L"text\\%ls_WIN32.dct", names.dictionary);
    if (!available(path))
        return false;
    for (const wchar_t* file : {L"title", L"option"}) {
        std::swprintf(path, std::size(path), L"SS\\%ls\\%ls.dat", names.region, file);
        if (!available(path) && !available(path, true))
            return false;
    }
    const bool latin = names.fontSuffix[0] == 'p';
    for (const wchar_t* font : {L"common", L"system"}) {
        if (latin && font[0] == L's')
            break; // Latin system glyphs use the common atlas.
        std::swprintf(path, std::size(path), L"Font\\%ls_%hs.fnt", font, names.fontSuffix);
        if (!available(path) && !available(path, true))
            return false;
    }
    return true;
}

bool readFont(const char* name, unsigned size, BYTE index, bool optional = false)
{
    wchar_t path[64];
    if (!MultiByteToWideChar(CP_ACP, 0, name, -1, path, std::size(path)))
        return false;
    if (!available(path) && !available(path, true))
        return optional;
    using Load = bool (__thiscall*)(BYTE*, short, short, const char*, BYTE);
    return at<Load>(0x716820)(at(messagesAddress), size, size, name, index);
}

bool reloadFonts(BYTE id)
{
    const char* fontSuffix = resources[id].fontSuffix;
    const bool latin = fontSuffix[0] == 'p';
    char name[40];
    std::snprintf(name, sizeof(name), "Font/common_%s.fnt", fontSuffix);
    if (!readFont(name, latin ? 64 : 28, 0))
        return false;

    // For Latin fonts the engine aliases the system buffer to the common font.
    // Restore the dedicated buffer before reading a different system font.
    slot<BYTE*>(messagesAddress + 0x100c) = slot<BYTE*>(0xc65c90);
    if (latin) {
        at<void (__thiscall*)(BYTE*)>(0x716e20)(at(messagesAddress));
        return true;
    }
    std::snprintf(name, sizeof(name), "Font/system_%s.fnt", fontSuffix);
    if (!readFont(name, 20, 1))
        return false;

    const BYTE* work = slot<BYTE*>(gameWorkAddress);
    if (!languageAtTitle() && slot<BYTE*>(messagesAddress + 0x1010)) {
        const unsigned stage = std::max(1u, static_cast<unsigned>(work[0x4fad]));
        const bool eventFont = (slot<DWORD>(messagesAddress + 0x1018) & 1) != 0;
        std::snprintf(name, sizeof(name), "Font/%s%u_%s.fnt", eventFont ? "event" : "stage", stage, fontSuffix);
        // Some bonus stages have no separate font for this region.
        return readFont(name, 28, 2, stage > 5);
    }
    return true;
}

bool loadDictionary(BYTE id)
{
    auto& dictionary = dictionaries[id];
    using Load = char (__thiscall*)(Dictionary*, const char*);
    return dictionary.index || at<Load>(0x4263f0)(&dictionary, "");
}

bool applyLanguage(BYTE next)
{
    if (!hasLocaleResources(next))
        return false;
    const BYTE previous = nativeLanguage();
    const BYTE previousResource = previous < std::size(resources) ? previous : BYTE{2};
    nativeLanguage() = next;
    if (!loadDictionary(next)) {
        nativeLanguage() = previous;
        return false;
    }
    const bool changeFonts = std::strcmp(resources[previousResource].fontSuffix, resources[next].fontSuffix) != 0;
    if ((changeFonts && !reloadFonts(next)) || !saveDigit(localeKey, next)) {
        nativeLanguage() = previous;
        if (changeFonts)
            reloadFonts(previousResource);
        return false;
    }

    savedLanguage = next;
    setMessageLanguage(at(messagesAddress), next);
    slot<int>(0xc0cda0) = next == 0 || next == 6 || next == 7 ? 14 : 16;
    return true;
}
}

unsigned languageIndex(unsigned id)
{
    const auto entry = std::find(gameLanguages.begin(), gameLanguages.end(), id);
    return entry == gameLanguages.end() ? 0 : static_cast<unsigned>(entry - gameLanguages.begin());
}

void initLanguageOptions(BYTE* image, const wchar_t* ini)
{
    gameImage = image;
    iniPath = ini;
    const wchar_t* filename = std::wcsrchr(ini, L'\\');
    if (!filename)
        return;
    const auto prefix = static_cast<size_t>(filename - ini + 1);
    constexpr wchar_t suffix[] = L"..\\BIO4\\";
    if (prefix + std::size(suffix) <= std::size(dataDirectory)) {
        std::wmemcpy(dataDirectory, ini, prefix);
        std::wcscpy(dataDirectory + prefix, suffix);
    }
    const int id = readDigit(localeKey);
    if (id >= 0 && gameLanguages[languageIndex(id)] == id && hasLocaleResources(static_cast<BYTE>(id)))
        savedLanguage = static_cast<BYTE>(id);
    const int subtitleSetting = readDigit(subtitlesKey);
    savedSubtitles = subtitleSetting <= 1 ? subtitleSetting : -1;
}

bool languageAtTitle()
{
    BYTE* work = slot<BYTE*>(gameWorkAddress);
    return work && (*reinterpret_cast<DWORD*>(work + 0x5024) & 0x8000);
}

bool languageChangeFailed() { return failed; }

void requestGameLanguage(BYTE id)
{
    failed = false;
    pendingLanguage = gameLanguages[languageIndex(id)] == id && id != nativeLanguage() ? id : noLanguage;
}

extern "C" void __thiscall initGameLanguage(BYTE* messages)
{
    // DirectInput can load the companion after the Steam language was set.
    // Apply the override before the engine chooses its startup fonts.
    if (savedLanguage != noLanguage) {
        const BYTE original = nativeLanguage();
        nativeLanguage() = savedLanguage;
        if (!loadDictionary(savedLanguage)) {
            savedLanguage = noLanguage;
            nativeLanguage() = original;
        }
    }
    at<void (__thiscall*)(BYTE*)>(0x7189b0)(messages);
}

extern "C" void __thiscall setMessageLanguage(BYTE* messages, BYTE id)
{
    // The memory-card and reset paths copy the saved or Steam language back.
    // Synchronize the message language before either path opens the next screen.
    if (savedLanguage != noLanguage)
        nativeLanguage() = id = savedLanguage;
    at<void (__thiscall*)(BYTE*, BYTE)>(0x716690)(messages, id);
}

extern "C" const char* __thiscall lookupGameLanguage(void* dictionary, const char* key)
{
    // Keep dictionaries alive for the session because game UI objects may retain
    // string pointers across a frame. Only redirect the shared game dictionary.
    if (dictionary == slot<void*>(dictionaryAddress) && savedLanguage != noLanguage &&
        dictionaries[savedLanguage].index)
        dictionary = &dictionaries[savedLanguage];
    return at<const char* (__thiscall*)(void*, const char*)>(0x4254f0)(dictionary, key);
}

extern "C" char __cdecl resourceLanguage()
{
    // The title and help textures use a second language enumeration.
    constexpr char ids[]{1, 1, 1, 3, 4, 5, 7, 8, 6};
    return savedLanguage == noLanguage ? at<char (__cdecl*)()>(0x6aa480)() : ids[savedLanguage];
}

extern "C" DWORD __cdecl loadLanguageTexture(const char* path, int mode, int count, void* layout,
                                              void* handles, void* textures, void* buffer)
{
    // The international executable selects English artwork for Japanese.
    if (nativeLanguage() == 0) {
        if (std::strcmp(path, "Title\\usa_press_Start.fix") == 0)
            path = "Title\\jpn_press_Start.fix";
        else if (std::strcmp(path, "option\\NewOption\\menu\\usa_NewOption.fix") == 0)
            path = "option\\NewOption\\menu\\jpn_NewOption.fix";
        else if (std::strcmp(path, "option\\NewOption\\howto\\usa_hd_HowTo.fix") == 0)
            path = "option\\NewOption\\howto\\jpn_hd_HowTo.fix";
        else if (std::strcmp(path, "option\\NewOption\\howto\\usa_sd_HowTo.fix") == 0)
            path = "option\\NewOption\\howto\\jpn_sd_HowTo.fix";
    }
    using Load = DWORD (__cdecl*)(const char*, int, int, void*, void*, void*, void*);
    return at<Load>(0x40b8e8)(path, mode, count, layout, handles, textures, buffer);
}

bool subtitlesEnabled() { return slot<BYTE>(subtitleAddress) != 0; }

bool saveSubtitles(bool enabled)
{
    if (!saveDigit(subtitlesKey, enabled))
        return false;
    savedSubtitles = enabled;
    at<char (__cdecl*)(char)>(0x93a4a0)(enabled);
    return true;
}

extern "C" char __cdecl setNativeSubtitles(char enabled)
{
    saveSubtitles(enabled != 0);
    return subtitlesEnabled();
}

extern "C" void __cdecl updateGameLanguage()
{
    at<void (__cdecl*)()>(0x407fdb)();
    if (!initializedSubtitles) {
        initializedSubtitles = true;
        if (savedSubtitles >= 0)
            at<char (__cdecl*)(char)>(0x93a4a0)(static_cast<char>(savedSubtitles));
    }
    if (pendingLanguage == noLanguage && lastOptionLanguage == noLanguage)
        return;

    BYTE* work = slot<BYTE*>(gameWorkAddress);
    if (!work || !slot<BYTE*>(systemSaveAddress))
        return;
    auto& flags = *reinterpret_cast<DWORD*>(work + 0x54);
    constexpr DWORD busy = 0x8200; // card access or inventory
    if (flags & busy)
        return;

    // This runs after the current frame was presented and before the native
    // reset check, so title and option assets can leave through their owners.
    const bool optionsOpen = slot<BYTE>(optionsOpenAddress) != 0;
    if (pendingLanguage != noLanguage) {
        const BYTE next = pendingLanguage;
        pendingLanguage = noLanguage;
        if (optionsOpen) {
            const BYTE previous = nativeLanguage();
            const bool title = languageAtTitle();
            failed = !applyLanguage(next);
            if (!failed && title) {
                at<void (__thiscall*)(BYTE*)>(0x740260)(at(optionsStateAddress));
                lastOptionLanguage = noLanguage;
                flags |= 0x04000000; // native in-process title reload
                return;
            }
            if (!failed && lastOptionLanguage == noLanguage)
                lastOptionLanguage = previous;
        }
    }
    if (!optionsOpen && lastOptionLanguage != noLanguage) {
        if (nativeLanguage() != lastOptionLanguage && !languageAtTitle())
            at<void (__cdecl*)()>(0x6ad2e0)();
        lastOptionLanguage = noLanguage;
    }
}
