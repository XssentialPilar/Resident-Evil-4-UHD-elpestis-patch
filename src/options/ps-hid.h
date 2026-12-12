#pragma once
#include <windows.h>
#include <xinput.h>

unsigned steamDeviceType(unsigned index);
unsigned hidDeviceType(unsigned index);
void initPlayStationHID(BYTE* image, const wchar_t* ini);
int __cdecl nativePadClaim(const GUID* guid);
DWORD WINAPI nativePadRead(DWORD index, XINPUT_STATE* state);
DWORD WINAPI nativePadWrite(DWORD index, XINPUT_VIBRATION* vibration);
DWORD WINAPI nativePadCaps(DWORD index, DWORD flags, XINPUT_CAPABILITIES* caps);
