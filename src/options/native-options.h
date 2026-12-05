#pragma once
#include <windows.h>

void initNativeOptions(BYTE* image, const wchar_t* ini);
int controllerSensitivity();
bool setControllerSensitivity(int percent);
unsigned displayMode(bool fullscreen);
bool vsyncEnabled();
void changeVideoOption(unsigned row);

extern "C" {
double __cdecl optionAimScale();
DWORD __cdecl optionSprint(DWORD buttons);
DWORD __cdecl optionInventoryFlip();
BOOL __cdecl optionAim();
bool __cdecl optionReload();
DWORD __cdecl optionStartupInterval(DWORD original);
void __cdecl optionDisplayReset(int width, int height, int refresh, DWORD interval, int fullscreen, int x, int y);
BOOL WINAPI optionMoveWindow(HWND window, int x, int y, int width, int height, BOOL repaint);
void __cdecl optionStartupWindow(HWND window);
}
