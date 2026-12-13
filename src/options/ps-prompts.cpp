#define WIN32_LEAN_AND_MEAN
#define NOMINMAX
#include <windows.h>
#include <bcrypt.h>
#include <d3d9.h>
#include <algorithm>
#include <atomic>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <iterator>
#include <memory>
#include "ps-prompts.h"
#ifdef ELP_PS_HID
#include "ps-hid.h"
#endif

extern "C" { uintptr_t promptStateAddress; }

namespace {
using namespace prompts;
struct Cell {
    unsigned short left, top, right, bottom, x, y, srcX, srcY, width, height;
};
struct Target {
    unsigned size;
    unsigned short width, height, first, count;
    BYTE digest[32];
};
#include "ps-data.inc"

constexpr GUID variantKey{0x67c58680,0x7d64,0x4bd7,{0xab,0xdc,0x80,0x88,0x83,0x09,0x83,0x3e}};
using Load = HRESULT (WINAPI*)(IDirect3DDevice9*, const void*, UINT, UINT, UINT, UINT, DWORD,
    D3DFORMAT, D3DPOOL, DWORD, DWORD, D3DCOLOR, void*, PALETTEENTRY*, IDirect3DTexture9**);
using Copy = HRESULT (WINAPI*)(IDirect3DSurface9*, const PALETTEENTRY*, const RECT*,
    IDirect3DSurface9*, const PALETTEENTRY*, const RECT*, DWORD, D3DCOLOR);
using Filter = HRESULT (WINAPI*)(IDirect3DBaseTexture9*, const PALETTEENTRY*, UINT, DWORD);
Load load;
Copy copySurface;
Filter filterTexture;
BYTE* game;
Mode mode;
ProductList forcePS, forceOriginal;
Mode slotMode[4]{};
Mode parseMode(const wchar_t* text) {
    return !_wcsicmp(text,L"playstation") ? Mode::PlayStation :
           !_wcsicmp(text,L"original") ? Mode::Original : Mode::Auto;
}
std::atomic<bool> lastPadPS{false};
std::atomic<bool> seen[8192]{};
constexpr GUID diagramKey{0x261052b9,0x2201,0x4acd,{0xa6,0x63,0x50,0xe0,0x88,0x13,0x9b,0x32}};
BCRYPT_ALG_HANDLE shaProvider;
wchar_t tracePath[MAX_PATH];
bool tracing;

template<class T> T& field(unsigned va) { return *reinterpret_cast<T*>(game + (va - 0x400000)); }

void trace(const char* event, unsigned a, unsigned b)
{
    if (!tracing) return;
    char line[120];
    int n = std::snprintf(line, sizeof line, "%s %u %u\r\n", event, a, b);
    HANDLE file = CreateFileW(tracePath, FILE_APPEND_DATA, FILE_SHARE_READ | FILE_SHARE_WRITE,
                             nullptr, OPEN_ALWAYS, FILE_ATTRIBUTE_NORMAL, nullptr);
    if (file == INVALID_HANDLE_VALUE) return;
    DWORD written;
    if (n > 0 && n < static_cast<int>(sizeof line)) WriteFile(file, line, n, &written, nullptr);
    CloseHandle(file);
}

// Resolve only the documented, versioned Steamworks interfaces on the game
// input thread. Do not load a second steam_api.dll or open a second session.
template <class F> F method(void* object, unsigned slot)
{
    return reinterpret_cast<F>((*static_cast<void***>(object))[slot]);
}

unsigned steamPad(unsigned index)
{

    using Handle = int (__cdecl*)();
    using Factory = void* (__cdecl*)(const char*, int*);
    using Generic = void* (__thiscall*)(void*, int, int, const char*);
    using Init = bool (__thiscall*)(void*, bool);
    using Pad = uint64_t (__thiscall*)(void*, int);
    using Type = int (__thiscall*)(void*, uint64_t);
    static void* input = nullptr;
    static DWORD failed = 0;
    static HMODULE owner = nullptr;
    if (input && owner != GetModuleHandleW(L"steamclient.dll")) input = nullptr;
    if (!input && failed && GetTickCount() - failed < 1000) return 0;
    if (!input) {
        HMODULE api = GetModuleHandleW(L"steam_api.dll");
        HMODULE client = GetModuleHandleW(L"steamclient.dll");
        if (!api || !client) return 0;
        failed = GetTickCount();
        owner = client;
        auto user = reinterpret_cast<Handle>(GetProcAddress(api, "SteamAPI_GetHSteamUser"));
        auto pipe = reinterpret_cast<Handle>(GetProcAddress(api, "SteamAPI_GetHSteamPipe"));
        auto factory = reinterpret_cast<Factory>(GetProcAddress(client, "CreateInterface"));
        if (!user || !pipe || !factory || !user() || !pipe()) return 0;
        void* steam = factory("SteamClient020", nullptr);
        if (!steam) return 0;
        void* candidate = method<Generic>(steam, 12)(steam, user(), pipe(), "SteamInput006");
        if (!candidate || !method<Init>(candidate, 0)(candidate, false)) return 0;
        input = candidate;
        failed = 0;
    }
    const auto handle = method<Pad>(input, 38)(input, index);
    return handle ? method<Type>(input, 37)(input, handle) : 0;
}

unsigned bucket(const void* texture)
{
    return ((reinterpret_cast<uintptr_t>(texture) >> 4) * 2654435761U) >> 19;
}

const Target* identify(const void* data, UINT bytes)
{
    auto it = std::lower_bound(std::begin(targets), std::end(targets), bytes,
        [](const Target& t, UINT n) { return t.size < n; });
    if (it == std::end(targets) || it->size != bytes || !shaProvider) return nullptr;
    BCRYPT_HASH_HANDLE hash = nullptr;
    if (BCryptCreateHash(shaProvider, &hash, nullptr, 0, nullptr, 0, 0) < 0) return nullptr;
    BYTE digest[32];
    const bool ok = BCryptHashData(hash, static_cast<BYTE*>(const_cast<void*>(data)), bytes, 0) >= 0 &&
                    BCryptFinishHash(hash, digest, sizeof digest, 0) >= 0;
    BCryptDestroyHash(hash);
    if (ok) {
        for (; it != std::end(targets) && it->size == bytes; ++it)
            if (!std::memcmp(it->digest, digest, sizeof digest)) return it;
    }
    return nullptr;
}

template<class T> struct Com {
    T* p = nullptr;
    ~Com() { if (p) p->Release(); }
    T* operator->() const { return p; }
};

// Cache decoded pixels only. Never retain the game's device or a default-pool
// surface across a display reset.
struct Atlas {
    std::unique_ptr<BYTE[]> pixels;
    UINT width = 0, height = 0;
    explicit Atlas(IDirect3DDevice9* device)
    {
        Com<IDirect3DTexture9> png;
        if (FAILED(load(device, atlasPng, sizeof atlasPng, UINT(-2), UINT(-2), 1, 0,
                        D3DFMT_A8R8G8B8, D3DPOOL_SYSTEMMEM, 1, 1, 0, nullptr, nullptr, &png.p))) return;
        D3DSURFACE_DESC desc{};
        if (!png.p || FAILED(png->GetLevelDesc(0, &desc)) || desc.Width != 2048 ||
            desc.Height > 2048 || desc.Format != D3DFMT_A8R8G8B8) return;
        width = desc.Width;
        height = desc.Height;
        D3DLOCKED_RECT lock{};
        if (FAILED(png->LockRect(0, &lock, nullptr, D3DLOCK_READONLY))) return;
        pixels.reset(new(std::nothrow) BYTE[width * height * 4]);
        if (pixels) for (unsigned y = 0; y < height; ++y)
            std::memcpy(pixels.get() + y * width * 4, static_cast<BYTE*>(lock.pBits) + y * lock.Pitch, width * 4);
        png->UnlockRect(0);
    }
};

// Title and pause menus can bind a decoded copy without the pack header.
// Check the face-button strip in BGRA order before changing a single cell.
bool stockButtons(const D3DLOCKED_RECT& lock)
{
    constexpr BYTE rgb[][3] = {{118,155,43},{13,137,211},{228,51,12},{250,214,0}};
    const BYTE* row = static_cast<const BYTE*>(lock.pBits) + 350 * lock.Pitch;
    for (unsigned i = 0; i < 4; ++i)
        for (int offset : {5,11,40}) {
            const BYTE* pixel = row + (1032 + i*64 + offset)*4;
            for (int k=0; k<3; ++k)
                if (std::abs(int(pixel[2-k])-rgb[i][k]) > 28) return false;
            if (pixel[3] < 200) return false;
        }
    return true;
}

bool compose(IDirect3DTexture9* source, const Target& target, bool checkStrip = false)
{
    Com<IDirect3DDevice9> device;
    if (!copySurface || !filterTexture || FAILED(source->GetDevice(&device.p))) return false;
    static const Atlas atlas(device.p);
    if (!atlas.pixels) return false;
    Com<IDirect3DTexture9> variant;
    UINT levels = source->GetLevelCount();
    if (FAILED(device->CreateTexture(target.width, target.height, levels, 0, D3DFMT_A8R8G8B8,
                                     D3DPOOL_MANAGED, &variant.p, nullptr))) return false;
    Com<IDirect3DSurface9> src, dst;
    if (FAILED(source->GetSurfaceLevel(0, &src.p)) || FAILED(variant->GetSurfaceLevel(0, &dst.p)) ||
        FAILED(copySurface(dst.p, nullptr, nullptr, src.p, nullptr, nullptr, 1, 0))) return false;
    D3DLOCKED_RECT lock{};
    if (FAILED(variant->LockRect(0, &lock, nullptr, 0))) return false;
    if (checkStrip && !stockButtons(lock)) {
        variant->UnlockRect(0);
        return false;
    }
    auto* base = static_cast<BYTE*>(lock.pBits);
    for (unsigned i = target.first; i < target.first + target.count; ++i) {
        const auto& c = cells[i];
        if (c.right > target.width || c.bottom > target.height || c.x+c.width > c.right ||
            c.y+c.height > c.bottom || c.srcX+c.width > atlas.width || c.srcY+c.height > atlas.height) {
            variant->UnlockRect(0);
            return false;
        }
        if (target.width == 1920 && (target.height == 2160 || target.height == 4320)) {
            // The printed manual sits on language-specific paper. Only
            // replace the masked area containing the old and new diagrams.
            for (unsigned y = 0; y < c.height; ++y) {
                const auto* tile = atlas.pixels.get() + ((c.srcY+y)*atlas.width+c.srcX)*4;
                auto* row = base + (y+c.y)*lock.Pitch + c.x*4;
                for (unsigned x = 0; x < c.width; ++x)
                    if (tile[x*4+3]) std::memcpy(row+x*4, tile+x*4, 4);
            }
            continue;
        }
        for (int y = c.top; y < c.bottom; ++y)
            std::memset(base + y*lock.Pitch + c.left*4, 0, (c.right-c.left)*4);
        for (int y = 0; y < c.height; ++y)
            std::memcpy(base + (y+c.y)*lock.Pitch + c.x*4,
                atlas.pixels.get() + ((c.srcY+y)*atlas.width+c.srcX)*4, c.width*4);
    }
    if (FAILED(variant->UnlockRect(0))) return false;
    if (levels > 1 && FAILED(filterTexture(variant.p, nullptr, 0, 5))) return false;
    // D3DSPD_IUNKNOWN makes the lifetime of the alternate follow the owner.
    const bool diagram = target.width == 1280 && (target.height == 1635 || target.height == 1636);
    return SUCCEEDED(source->SetPrivateData(diagram ? diagramKey : variantKey, variant.p, sizeof(IUnknown*), D3DSPD_IUNKNOWN));
}
// Only the menu font can use this fallback. Other packs still require exact hashes.
bool menuFont(IDirect3DBaseTexture9* texture)
{
    if (texture->GetType() != D3DRTYPE_TEXTURE) return false;
    auto* source = static_cast<IDirect3DTexture9*>(texture);
    D3DSURFACE_DESC desc{};
    if (FAILED(source->GetLevelDesc(0,&desc)) || desc.Width != 2048 || desc.Height != 768 ||
        (desc.Usage & (D3DUSAGE_RENDERTARGET | D3DUSAGE_DEPTHSTENCIL))) return false;
    constexpr GUID checked{0x09ff2e52,0x0b11,0x4522,{0x87,0x30,0xb9,0xaf,0xf5,0x52,0xae,0x2c}};
    DWORD marker=1, size=sizeof marker;
    if (SUCCEEDED(source->GetPrivateData(checked,&marker,&size))) return false;
    source->SetPrivateData(checked,&marker,sizeof marker,0);
    for (const auto& t : targets) {
        if (t.width != desc.Width || t.height != desc.Height || t.count != 8) continue;
        const bool matched = compose(source,t,true);
        trace("font-match/format",matched,desc.Format);
        if (matched) seen[bucket(texture)].store(true);
        return matched;
    }
    return false;
}
} // namespace

void initPrompts(BYTE* image, const wchar_t* ini)
{
    game = image;
    promptStateAddress = reinterpret_cast<uintptr_t>(&field<void*>(0x10ecb2c));
    load = field<Load>(0x1710d18);
    HMODULE d3dx = GetModuleHandleW(L"d3dx9_43.dll");
    if (d3dx) {
        copySurface = reinterpret_cast<Copy>(GetProcAddress(d3dx, "D3DXLoadSurfaceFromSurface"));
        filterTexture = reinterpret_cast<Filter>(GetProcAddress(d3dx, "D3DXFilterTexture"));
    }
    wchar_t value[32];
    GetPrivateProfileStringW(L"CONTROLLER", L"PromptStyle", L"auto", value, std::size(value), ini);
    mode = !_wcsicmp(value, L"playstation") ? Mode::PlayStation :
           !_wcsicmp(value, L"original") ? Mode::Original : Mode::Auto;
    auto readList = [&](const wchar_t* key, ProductList& list) {
        wchar_t text[1024];
        DWORD n = GetPrivateProfileStringW(L"CONTROLLER",key,L"",text,std::size(text),ini);
        list.parse(n < std::size(text)-1 ? text : L"");
    };
    readList(L"PlayStationProducts", forcePS);
    readList(L"OriginalProducts", forceOriginal);
    for (unsigned i = 0; i < 4; ++i) {
        wchar_t key[] = L"PromptStyleXInput0";
        key[std::size(key)-2] += i;
        GetPrivateProfileStringW(L"CONTROLLER",key,L"auto",value,std::size(value),ini);
        slotMode[i] = parseMode(value);
    }
    if (mode != Mode::Original && BCryptOpenAlgorithmProvider(&shaProvider, BCRYPT_SHA256_ALGORITHM, nullptr, 0) < 0)
        mode = Mode::Original;
    if (GetPrivateProfileIntW(L"CONTROLLER", L"PromptTrace", 0, ini) &&
        std::wcslen(ini) + 12 < std::size(tracePath)) {
        std::wcscpy(tracePath, ini);
        std::wcscat(tracePath, L".prompts.log");
        tracing = true;
    }
}

// The 0810:0001 identifier is also sold on single generic pads. Require
// exactly the two joystick collections of the Twin USB adapter.
bool twinUSB()
{
    static ULONGLONG next;
    static bool result;
    auto now = GetTickCount64();
    if (now < next) return result;
    next = now + 1000;
    result = false;
    RAWINPUTDEVICELIST devices[128];
    UINT count = std::size(devices);
    UINT n = GetRawInputDeviceList(devices,&count,sizeof(devices[0]));
    if (n == UINT(-1)) return false;
    unsigned ports = 0;
    for (UINT i=0; i<n; ++i) {
        if (devices[i].dwType != RIM_TYPEHID) continue;
        RID_DEVICE_INFO info{};
        UINT bytes = info.cbSize = sizeof info;
        if (GetRawInputDeviceInfoW(devices[i].hDevice,RIDI_DEVICEINFO,&info,&bytes)==UINT(-1)) continue;
        const auto& hid = info.hid;
        if (hid.dwVendorId != 0x0810 || hid.dwProductId != 1 || hid.usUsagePage != 1 ||
            (hid.usUsage != 4 && hid.usUsage != 5)) continue;
        wchar_t path[512]{};
        UINT len = std::size(path)-1;
        if (GetRawInputDeviceInfoW(devices[i].hDevice,RIDI_DEVICENAME,path,&len)==UINT(-1) || len >= std::size(path)) return false;
        CharUpperBuffW(path,len);
        unsigned port = std::wcsstr(path,L"&COL01#") ? 1 : std::wcsstr(path,L"&COL02#") ? 2 : 0;
        if (!port || (ports & port)) return false;
        ports |= port;
    }
    return result = (ports == 3);
}

bool directStyle(uint32_t id)
{
    if (mode != Mode::Auto) return mode == Mode::PlayStation;
    if (!id || forceOriginal.contains(id)) return false;
    return forcePS.contains(id) || knownProduct(id) || (id == twinAdapter && twinUSB());
}

void recordPad(unsigned source, unsigned id, bool ps)
{
    lastPadPS.store(ps);
    static unsigned prevSource = ~0u, prevId;
    if (!tracing || (source == prevSource && id == prevId)) return;
    prevSource = source;
    prevId = id;
    char label[64];
    if (source == 4) std::snprintf(label,sizeof label,"DirectInput %04X:%04X",id>>16,id&65535);
    else std::snprintf(label,sizeof label,"slot %u type",source);
    trace(label,id,ps);
}

#ifdef ELP_PS_HID
unsigned steamDeviceType(unsigned index) { return steamPad(index); }
#endif

extern "C" void __cdecl promptDirectPad()
{
    field<volatile DWORD>(0xc06f44) = 3; // replay the original device selection
    auto id = directProduct(&field<char>(0xc66c38));
    recordPad(4,id,directStyle(id));
}

void selectSlot(unsigned index, unsigned type)
{
    if (index >= 4) return;
    Mode style = mode == Mode::Auto ? slotMode[index] : mode;
    recordPad(index,type,usePS(style,2,nullptr,type));
}

extern "C" void __cdecl promptSlot(unsigned offset)
{
    if (offset >= 4 * 0x58 || offset % 0x58) return;
    const unsigned index = offset / 0x58;
#ifdef ELP_PS_HID
    if (auto native = hidDeviceType(index)) return selectSlot(index,native);
#endif
    selectSlot(index, mode == Mode::Auto ? steamPad(index) : 0);
}

bool psActive()
{
    unsigned input = field<volatile DWORD>(0xc06f44);
    return (input == 2 || input == 3) && lastPadPS.load();
}

extern "C" HRESULT WINAPI promptLoad(IDirect3DDevice9* device, const void* data, UINT size, UINT w,
    UINT h, UINT levels, DWORD usage, D3DFORMAT format, D3DPOOL pool, DWORD filter,
    DWORD mipFilter, D3DCOLOR key, void* info, PALETTEENTRY* palette, IDirect3DTexture9** result)
{
    HRESULT hr = load(device, data, size, w, h, levels, usage, format, pool, filter, mipFilter, key, info, palette, result);
    if (FAILED(hr) || mode == Mode::Original || !data || !result || !*result) return hr;
    const Target* target = identify(data, size);
    if (!target) return hr;
    D3DSURFACE_DESC desc{};
    DWORD index = static_cast<DWORD>(target - targets);
    if (SUCCEEDED((*result)->GetLevelDesc(0, &desc)) && desc.Width == target->width &&
        desc.Height == target->height) {
        // Prepare while the game is loading the resource, before any input switch.
        if (!compose(*result, *target)) {
            trace("fallback-index/bytes", index, size);
            return hr;
        }
        seen[bucket(*result)].store(true);
        trace("texture-index/bytes", index, size);
    }
    return hr;
}

extern "C" IDirect3DBaseTexture9* __cdecl promptSelect(IDirect3DBaseTexture9* texture)
{
    if (!texture || !lastPadPS.load()) return texture;
    const bool active = psActive();
    if (!seen[bucket(texture)].load() && (!active || !menuFont(texture))) return texture;
    IDirect3DTexture9* alternate = nullptr;
    DWORD size = sizeof alternate;
    if (!active || FAILED(texture->GetPrivateData(variantKey, &alternate, &size))) {
        // The diagram belongs to the last pad even while navigating with the mouse.
        size = sizeof alternate;
        if (FAILED(texture->GetPrivateData(diagramKey, &alternate, &size))) {
            if (!active || !menuFont(texture)) return texture;
            size = sizeof alternate;
            if (FAILED(texture->GetPrivateData(variantKey, &alternate, &size))) return texture;
        }
    }
    if (!alternate) return texture;
    if (tracing) {
        static std::atomic<bool> reported[8192]{};
        if (!reported[bucket(texture)].exchange(true)) {
            D3DSURFACE_DESC desc{};
            if (SUCCEEDED(alternate->GetLevelDesc(0,&desc))) trace("playstation-bound",desc.Width,desc.Height);
        }
    }
    alternate->Release(); // GetPrivateData added a reference. The owner still holds its own.
    return alternate;
}

extern "C" const char* __cdecl promptFooter(const char* stock)
{
    if (!stock) return stock;
    const unsigned device = field<volatile DWORD>(0xc06f44);
    if (tracing) {
        static unsigned previous = ~0u;
        unsigned state = (device << 1) | unsigned(lastPadPS.load());
        if (previous != state) trace("footer-device/ps", device, state & 1);
        previous = state;
    }
    if (device != 2 && device != 3) return stock;
    static thread_local char text[256];
    const size_t length = std::strlen(stock);
    if (length >= sizeof text) return stock;
    std::memcpy(text, stock, length + 1);
    for (char* p = text; *p; ++p) {
        if (*p != '^' || std::strncmp(p,"^9175",5) || !p[5] || !p[6] || p[7] != '^') continue;
        // Localized Return and Escape keys share a fixed-width inline glyph syntax.
        switch ((p[5]-'0')*10 + p[6]-'0') {
        case 55: case 81: case 82: case 83: case 84:
            std::memcpy(p,"^917543^",8);
            break;
        case 56: case 85:
            std::memcpy(p,"^917545^",8);
            break;
        }
        p += 7;
    }
    return text;
}

// A mouse hover changes the key legends but does not rename the last pad.
// A null result delegates both stock strings to the original language table.
const char* psControllerText(unsigned language, bool hint)
{
    if (!lastPadPS.load()) return nullptr;
    struct Label { const char* row; const char* help; };
    constexpr Label english{"PLAYSTATION CONTROLLER", "Change the PlayStation controller button assignment."};
    static constexpr Label labels[]{
        {"PLAYSTATION コントローラー", "PlayStation コントローラーのボタン配置を変更します。"},
        english, english,
        {"PLAYSTATION-CONTROLLER", "Tastenbelegung des PlayStation-Controllers ändern."},
        {"MANETTE PLAYSTATION", "Modifier les commandes de la manette PlayStation."},
        {"MANDO PLAYSTATION", "Cambiar las asignaciones del mando PlayStation."},
        {"PLAYSTATION 控制器", "變更 PlayStation 控制器的按鈕配置。"},
        {"PLAYSTATION 手柄", "更改 PlayStation 手柄的按键配置。"},
        {"CONTROLLER PLAYSTATION", "Modifica i comandi del controller PlayStation."}
    };
    const auto& label = language < std::size(labels) ? labels[language] : english;
    return hint ? label.help : label.row;
}

const char* psControlHelp(unsigned language)
{
    constexpr const char* english = "Use the reload key or press Circle or Square, depending on the layout.";
    static const char* const text[]{
        "キーボードのリロードキー、または操作タイプに応じて丸か四角を押します。",
        english, english,
        "Nutze die Nachladetaste oder je nach Belegung Kreis oder Quadrat.",
        "Utilisez la touche de recharge ou, selon la configuration, Rond ou Carré.",
        "Usa la tecla de recarga o pulsa círculo o cuadrado según la configuración.",
        "使用鍵盤的換彈鍵，或依配置按控制器的圓圈鍵或方塊鍵。",
        "使用键盘的换弹键，或按配置按下手柄的圆圈键或方块键。",
        "Usa il tasto di ricarica o premi Cerchio o Quadrato in base alla configurazione."
    };
    return language < std::size(text) ? text[language] : english;
}
