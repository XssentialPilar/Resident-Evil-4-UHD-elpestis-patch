#pragma once
#include <cstdint>

namespace prompts {
enum class Mode { Auto, Original, PlayStation };

// RE4 caches the last DirectInput product GUID as PPPPVVVV-... .
inline bool sonyProduct(const char* guid)
{
    if (!guid) return false;
    unsigned value = 0;
    for (int i = 0; i < 8; ++i) {
        unsigned c = static_cast<unsigned char>(guid[i]);
        if (c >= '0' && c <= '9') c -= '0';
        else if ((c | 32) >= 'a' && (c | 32) <= 'f') c = (c | 32) - 'a' + 10;
        else return false;
        value = (value << 4) | c;
    }
    if (guid[8] != '-' || (value & 0xffff) != 0x054c) return false;
    switch (value >> 16) {
    case 0x0268: // DualShock 3
    case 0x05c4: case 0x09cc: case 0x0ba0: // DualShock 4 and USB adapter
    case 0x0ce6: case 0x0df2: // DualSense and Edge
        return true;
    default:
        return false;
    }
}

inline bool usePS(Mode mode, unsigned input, const char* guid, unsigned steamType)
{
    if (input != 2 && input != 3) return false;
    if (mode != Mode::Auto) return mode == Mode::PlayStation;
    if (input == 3) return sonyProduct(guid);
    return steamType == 5 || steamType == 12 || steamType == 13;
}
}

#ifdef _WIN32
void initPrompts(unsigned char* image, const wchar_t* ini);
bool psActive();
const char* psControllerText(unsigned language, bool hint);
const char* psControlHelp(unsigned language);
extern "C" void shimPromptLoad(), shimPromptBind(), shimPromptState(), shimPromptInput(), shimDirectPad(), shimControllerName();
#endif
