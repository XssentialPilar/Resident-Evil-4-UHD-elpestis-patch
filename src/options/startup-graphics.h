#pragma once
#include <windows.h>
#include <d3dx9.h>
#include <cstdio>
#include <cstring>
#include <cwchar>
#include <iterator>

// These startup calls precede DirectInput8Create. The game exits with code 1
// on failure, before the regular companion log is opened. Leave normal loads
// unchanged and retain the game's own error path after one recovery attempt.
namespace startup {
inline BYTE* image;
inline BYTE* at(DWORD va) { return image + (va - 0x400000); }

inline void report(const char* stage, HRESULT first, HRESULT second)
{
    wchar_t path[MAX_PATH];
    DWORD n = GetModuleFileNameW(nullptr,path,MAX_PATH);
    if (!n || n >= MAX_PATH) return;
    auto* sep = std::wcsrchr(path,L'\\');
    constexpr wchar_t log[] = L"\\elpestis-startup.log";
    if (!sep || sep-path + std::size(log) > MAX_PATH) return;
    std::wcscpy(sep,log);
    auto file = CreateFileW(path,FILE_APPEND_DATA,FILE_SHARE_READ,nullptr,OPEN_ALWAYS,FILE_ATTRIBUTE_NORMAL,nullptr);
    if (file == INVALID_HANDLE_VALUE) return;
    SYSTEMTIME t{};
    GetLocalTime(&t);
    char text[160];
    int count = std::snprintf(text,sizeof text,"%04u-%02u-%02u %02u:%02u:%02u %s initial=0x%08lx retry=0x%08lx\r\n",
        t.wYear,t.wMonth,t.wDay,t.wHour,t.wMinute,t.wSecond,stage,static_cast<DWORD>(first),static_cast<DWORD>(second));
    DWORD written;
    if (count > 0 && count < int(sizeof text)) WriteFile(file,text,count,&written,nullptr);
    CloseHandle(file);
}

template<class T> void clear(T** out)
{
    if (out && *out) {
        (*out)->Release();
        *out = nullptr;
    }
}

inline HRESULT WINAPI compile(const char* source, UINT length, const D3DXMACRO* defines, ID3DXInclude* include,
    const char* entry, const char* profile, DWORD flags, ID3DXBuffer** code, ID3DXBuffer** errors, ID3DXConstantTable** constants)
{
    auto original = *reinterpret_cast<decltype(&D3DXCompileShader)*>(at(0x1710d14));
    // Only release buffers actually produced by this attempt. Some failures
    // leave output parameters untouched, including the game's error slot.
    ID3DXBuffer *compiled = nullptr, *messages = nullptr;
    ID3DXConstantTable* table = nullptr;
    auto run = [&](DWORD options) {
        return original(source,length,defines,include,entry,profile,options,
                        code ? &compiled : nullptr, errors ? &messages : nullptr, constants ? &table : nullptr);
    };
    HRESULT result = run(flags);
    if (FAILED(result)) {
        HRESULT first = result;
        clear(&compiled);
        clear(&messages);
        clear(&table);
        result = run(flags | D3DXSHADER_SKIPOPTIMIZATION);
        report(profile,first,result);
    }
    if (code) *code = compiled;
    if (errors) *errors = messages;
    if (constants) *constants = table;
    return result;
}

inline HRESULT WINAPI vertex(IDirect3DDevice9* device, const DWORD* code, IDirect3DVertexShader9** out)
{
    HRESULT first = device->CreateVertexShader(code,out);
    if (SUCCEEDED(first)) return first;
    Sleep(35);
    HRESULT second = device->CreateVertexShader(code,out);
    report("CreateVertexShader",first,second);
    return second;
}

inline HRESULT WINAPI texture(IDirect3DDevice9* device, const char* name, UINT w, UINT h, UINT levels,
    DWORD usage, D3DFORMAT format, D3DPOOL pool, DWORD filter, DWORD mip, D3DCOLOR key, D3DXIMAGE_INFO* info,
    PALETTEENTRY* palette, IDirect3DTexture9** result)
{
    auto original = *reinterpret_cast<decltype(&D3DXCreateTextureFromFileExA)*>(at(0x1710d1c));
    HRESULT first = original(device,name,w,h,levels,usage,format,pool,filter,mip,key,info,palette,result);
    if (SUCCEEDED(first)) return first;
    // Resolve the stock texture relative to Bin32 even with a different CWD.
    wchar_t path[MAX_PATH];
    DWORD n = GetModuleFileNameW(nullptr,path,MAX_PATH);
    auto* sep = n && n < MAX_PATH ? std::wcsrchr(path,L'\\') : nullptr;
    constexpr wchar_t asset[] = L"\\..\\BIO4\\test\\Rocks.tga";
    HMODULE d3dx = GetModuleHandleW(L"d3dx9_43.dll");
    auto wide = d3dx ? reinterpret_cast<decltype(&D3DXCreateTextureFromFileExW)>(
        GetProcAddress(d3dx,"D3DXCreateTextureFromFileExW")) : nullptr;
    Sleep(35);
    HRESULT second;
    if (sep && sep-path + std::size(asset) <= MAX_PATH && wide && name && !_stricmp(name,"BIO4\\test\\Rocks.tga")) {
        std::wcscpy(sep,asset);
        second = wide(device,path,w,h,levels,usage,format,pool,filter,mip,key,info,palette,result);
    } else {
        second = original(device,name,w,h,levels,usage,format,pool,filter,mip,key,info,palette,result);
    }
    report("StartupTexture",first,second);
    return second;
}

// Run only on the verified x86 image. No D3D calls, file I/O, threads or
// library loads here. All recovery work runs later on the rendering thread.
inline bool prepare(BYTE* base)
{
    using Fn = void(*)();
    struct Site { DWORD va; BYTE size; BYTE before[9]; Fn replacement; };
    const Site sites[]{
        {0x94c050,5,{0xe8,0x8d,0x2e,0x0a,0x00},reinterpret_cast<Fn>(texture)},
        {0x97f396,5,{0xe8,0x4d,0xfb,0x06,0x00},reinterpret_cast<Fn>(compile)},
        {0x97f433,5,{0xe8,0xb0,0xfa,0x06,0x00},reinterpret_cast<Fn>(compile)},
        {0x97f3d8,9,{0x8b,0x87,0x6c,0x01,0x00,0x00,0x56,0xff,0xd0},reinterpret_cast<Fn>(vertex)}
    };
    image = base;
    for (auto& s : sites)
        if (std::memcmp(at(s.va),s.before,s.size)) return false;
    DWORD old[std::size(sites)]{};
    size_t i = 0;
    for (; i<std::size(sites); ++i)
        if (!VirtualProtect(at(sites[i].va),sites[i].size,PAGE_EXECUTE_READWRITE,&old[i])) break;
    const bool ready = i==std::size(sites);
    if (ready) for (auto& s : sites) {
        BYTE* start = at(s.va);
        BYTE* call = start;
        if (s.size == 9) *call++ = 0x56; // preserve the original device argument (ESI)
        *call = 0xe8;
        DWORD delta = reinterpret_cast<DWORD>(s.replacement) - reinterpret_cast<DWORD>(call+5);
        std::memcpy(call+1,&delta,4);
        std::memset(call+5,0x90,(start+s.size)-(call+5));
        FlushInstructionCache(GetCurrentProcess(),start,s.size);
    }
    while (i) {
        --i;
        DWORD ignored;
        VirtualProtect(at(sites[i].va),sites[i].size,old[i],&ignored);
    }
    return ready;
}
}
