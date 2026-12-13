#pragma once
#include <cstdint>
#include "ps-recognition.h"

namespace prompts {
enum class Mode { Auto, Original, PlayStation };

inline bool usePS(Mode mode, unsigned input, const char* guid, unsigned steamType)
{
    if (input != 2 && input != 3) return false;
    if (mode != Mode::Auto) return mode == Mode::PlayStation;
    if (input == 3) return knownProduct(directProduct(guid));
    return steamType == 5 || steamType == 12 || steamType == 13;
}
}

#ifdef _WIN32
void initPrompts(unsigned char* image, const wchar_t* ini);
bool psActive();
const char* psControllerText(unsigned language, bool hint);
const char* psControlHelp(unsigned language);
extern "C" void shimMenuTexture(), shimPageTexture(), shimSpriteTexture(), shimPanelTexture(), shimQuadTexture();
extern "C" void shimFooter(), shimPromptLoad(), shimPromptBind(), shimPromptState(), shimPromptInput(), shimDirectPad(), shimControllerName();
#endif
