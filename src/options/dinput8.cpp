// Compatibility build of selected re4_tweaks 1.9.1 fixes.
// Original project by nipkow and contributors. See ../../licenses/re4_tweaks.txt.
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include "extras.h"
#include <cwchar>
#include <iterator>

struct IUnknown;
bool prepareStartupGraphics(BYTE* image);

namespace {
constexpr DWORD nativeChecksum = 0x8c076b;
constexpr DWORD acousticNativeChecksum = 0x8be1c1;
constexpr DWORD schedulerNativeChecksum = 0x8c2764;
constexpr DWORD transitionNativeChecksum = 0x8be52f;
constexpr DWORD previousNativeChecksum = 0x8be805;
constexpr DWORD nativeImageSize = 0x1388000;
constexpr DWORD nativeTimestamp = 0x5a6192e5;
HMODULE self;
HMODULE systemInput;
INIT_ONCE once = INIT_ONCE_STATIC_INIT;

bool isSupportedNativeImage(const BYTE* image)
{
    const auto* dos = reinterpret_cast<const IMAGE_DOS_HEADER*>(image);
    if (dos->e_magic != IMAGE_DOS_SIGNATURE || dos->e_lfanew < 0 || dos->e_lfanew > 4096)
        return false;
    const auto* pe = reinterpret_cast<const IMAGE_NT_HEADERS32*>(image + dos->e_lfanew);
    return pe->Signature == IMAGE_NT_SIGNATURE &&
           pe->FileHeader.Machine == IMAGE_FILE_MACHINE_I386 &&
           pe->FileHeader.TimeDateStamp == nativeTimestamp &&
           pe->OptionalHeader.SizeOfImage == nativeImageSize &&
           (pe->OptionalHeader.CheckSum == nativeChecksum ||
            pe->OptionalHeader.CheckSum == acousticNativeChecksum ||
            pe->OptionalHeader.CheckSum == schedulerNativeChecksum ||
            pe->OptionalHeader.CheckSum == transitionNativeChecksum ||
            pe->OptionalHeader.CheckSum == previousNativeChecksum);
}

BOOL CALLBACK initialize(PINIT_ONCE, PVOID, PVOID*)
{
    wchar_t dinputPath[MAX_PATH];
    const UINT systemLength = GetSystemDirectoryW(dinputPath, std::size(dinputPath));
    if (systemLength && systemLength + std::size(L"\\dinput8.dll") <= std::size(dinputPath)) {
        std::wcscpy(dinputPath + systemLength, L"\\dinput8.dll");
        systemInput = LoadLibraryExW(dinputPath, nullptr, LOAD_LIBRARY_SEARCH_SYSTEM32);
    }
    if (!systemInput || systemInput == self)
        return TRUE;

    auto* image = reinterpret_cast<BYTE*>(GetModuleHandleW(nullptr));
    wchar_t gamePath[MAX_PATH];
    const DWORD gameLength = GetModuleFileNameW(reinterpret_cast<HMODULE>(image), gamePath, std::size(gamePath));
    if (!gameLength || gameLength >= std::size(gamePath))
        return TRUE;
    const wchar_t* exe = std::wcsrchr(gamePath, L'\\');
    if (!exe || _wcsicmp(exe + 1, L"bio4.exe") != 0)
        return TRUE;

    wchar_t path[MAX_PATH];
    const DWORD length = GetModuleFileNameW(self, path, std::size(path));
    if (!length || length >= std::size(path))
        return TRUE;
    wchar_t* name = std::wcsrchr(path, L'\\');
    if (!name || static_cast<size_t>(name + 1 - path) + std::size(L"re4_tweaks-compat.log") > std::size(path))
        return TRUE;
    std::wcscpy(name + 1, L"re4_tweaks-compat.log");
    const HANDLE status = CreateFileW(path, GENERIC_WRITE, FILE_SHARE_READ, nullptr, CREATE_ALWAYS,
                                      FILE_ATTRIBUTE_NORMAL, nullptr);
    std::wcscpy(name + 1, L"dinput8.ini");
    if (isSupportedNativeImage(image)) {
        if (status != INVALID_HANDLE_VALUE) {
            constexpr char header[] = "Elpestis Patch v1.0.9\r\n";
            DWORD written;
            WriteFile(status, header, sizeof(header) - 1, &written, nullptr);
        }
        installExtras(image, path, status);
    }
    if (status != INVALID_HANDLE_VALUE)
        CloseHandle(status);
    return TRUE;
}

template <typename Function>
Function real(const char* name)
{
    InitOnceExecuteOnce(&once, initialize, nullptr, nullptr);
    if (!systemInput || systemInput == self)
        return nullptr;
    return reinterpret_cast<Function>(GetProcAddress(systemInput, name));
}
}

BOOL WINAPI DllMain(HINSTANCE instance, DWORD reason, LPVOID)
{
    if (reason == DLL_PROCESS_ATTACH) {
        self = instance;
        auto* image = reinterpret_cast<BYTE*>(GetModuleHandleW(nullptr));
        if (image && isSupportedNativeImage(image)) {
            wchar_t path[MAX_PATH];
            DWORD n = GetModuleFileNameW(nullptr,path,MAX_PATH);
            const auto* exe = n && n < MAX_PATH ? std::wcsrchr(path,L'\\') : nullptr;
            if (exe && !_wcsicmp(exe+1,L"bio4.exe")) prepareStartupGraphics(image);
        }
    }
    return TRUE;
}

extern "C" __declspec(dllexport) HRESULT WINAPI DirectInput8Create(HINSTANCE instance, DWORD version, REFIID iid,
                                                                   void** result, IUnknown* outer)
{
    const auto original = real<decltype(&DirectInput8Create)>("DirectInput8Create");
    return original ? original(instance, version, iid, result, outer) : E_FAIL;
}

extern "C" __declspec(dllexport) HRESULT WINAPI DllCanUnloadNow()
{
    const auto original = real<decltype(&DllCanUnloadNow)>("DllCanUnloadNow");
    return original ? original() : S_FALSE;
}

extern "C" __declspec(dllexport) HRESULT WINAPI DllGetClassObject(REFCLSID clsid, REFIID iid, void** result)
{
    const auto original = real<decltype(&DllGetClassObject)>("DllGetClassObject");
    return original ? original(clsid, iid, result) : CLASS_E_CLASSNOTAVAILABLE;
}

extern "C" __declspec(dllexport) HRESULT WINAPI DllRegisterServer()
{
    const auto original = real<decltype(&DllRegisterServer)>("DllRegisterServer");
    return original ? original() : E_FAIL;
}

extern "C" __declspec(dllexport) HRESULT WINAPI DllUnregisterServer()
{
    const auto original = real<decltype(&DllUnregisterServer)>("DllUnregisterServer");
    return original ? original() : E_FAIL;
}
