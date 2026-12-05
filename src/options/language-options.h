#pragma once
#include <windows.h>
#include <array>

inline constexpr std::array<BYTE, 8> gameLanguages{2, 3, 4, 5, 8, 0, 6, 7};

struct LanguageLabels {
    const char* title;
    const char* entranceHint;
    const char* language;
    const char* languageHint;
    const char* titleLanguageHint;
    const char* subtitles;
    const char* subtitlesHint;
    const char* loadError;
    const char* names[gameLanguages.size()];
};

const LanguageLabels& languageLabels(unsigned id);
unsigned languageIndex(unsigned id);
void initLanguageOptions(BYTE* image, const wchar_t* ini);
void requestGameLanguage(BYTE id);
bool languageChangeFailed();
bool subtitlesEnabled();
bool saveSubtitles(bool enabled);
bool languageAtTitle();

extern "C" void __thiscall initGameLanguage(BYTE* messages);
extern "C" void __cdecl updateGameLanguage();
extern "C" void __thiscall setMessageLanguage(BYTE* messages, BYTE id);
extern "C" const char* __thiscall lookupGameLanguage(void* dictionary, const char* key);
extern "C" char __cdecl resourceLanguage();
extern "C" DWORD __cdecl loadLanguageTexture(const char* path, int mode, int count, void* layout,
                                              void* handles, void* textures, void* buffer);
extern "C" char __cdecl setNativeSubtitles(char enabled);
