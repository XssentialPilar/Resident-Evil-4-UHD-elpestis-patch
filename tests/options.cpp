#include "extras.h"
#include "startup-graphics.h"
#ifdef ELP_PS_HID
#include "ps-hid.h"
#endif
#include "language-options.h"
#include "native-options.h"
#include "volume-mix.h"
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <string>
#include <vector>

extern "C" void extrasAppendRow(), extrasEnter(unsigned), extrasFrame(BYTE*);
extern "C" const char* extrasEntranceHint(unsigned);
extern "C" void __thiscall nativeVideoRows(BYTE*, const char*, const char*, float, int, int);
extern "C" void nativeVideoAdjust(unsigned, BYTE*);
extern "C" void nativeControlRows();
extern "C" const char* nativeControlHint(BYTE*, unsigned, const char*);
extern "C" int nativeControlAdjust(BYTE*);
extern "C" void shimKnife();
extern "C" HRESULT __cdecl queryCueStatus(void*, DWORD*);
extern "C" volatile LONG extrasMask;

namespace {
BYTE* image;
BYTE menu[0x1b0]{};
BYTE work[0x5100]{};
BYTE systemSave[0x40]{};
std::vector<const char*> rows;
std::vector<std::string> values;
const char* heading;
const char* description;
int hoverRow = -1;
DWORD mousePress;
unsigned changeSounds;
unsigned pickupCalls;
unsigned audioRefreshes;
int lastMovieVolume;
int lastSoundId;
bool canReload = true;
BYTE player[0x7dc]{}, weaponHolder[0x38]{};
void* weaponMethods[20]{};
void** weapon = weaponMethods;
bool back;
bool validDictionary = true;
unsigned loadedFonts, reloadedOptions, closedOptions;
BYTE messageLanguage;

BYTE* at(DWORD address)
{
    return image + address - 0x400000;
}

void check(bool okay, const char* message)
{
    if (!okay) {
        std::fprintf(stderr, "FAIL: %s\n", message);
        std::exit(1);
    }
}

template <typename T>
T& use(BYTE* pointer)
{
    return *reinterpret_cast<T*>(pointer);
}

extern "C" volatile LONG extrasMask;

__attribute__((naked)) BYTE* runStick(BYTE*, BYTE*, BYTE*)
{
    __asm__("pushl %esi\n pushl %ebp\n movl 12(%esp),%esi\n movl 16(%esp),%ebp\n"
            "movl $0x1e0,%eax\n call *20(%esp)\n popl %ebp\n popl %esi\n ret");
}

void checkStick()
{
    BYTE frame[0x540]{};
    BYTE* base = frame + sizeof(frame);
    const LONG saved = extrasMask;
    // Return just before the game dereferences the shared pointer.
    BYTE* end = at(0x967e64);
    const BYTE original = *end;
    *end = 0xc3;
    FlushInstructionCache(GetCurrentProcess(), at(0x967e0f), 0x56);
    for (int limit : {10, 30}) {
        base[-0x52d] = static_cast<BYTE>(-limit);
        base[-0x501] = limit;
        for (int raw : {0, 64}) {
            extrasMask = raw;
            for (int x = -128; x <= 127; ++x)
                for (int y = -128; y <= 127; ++y) {
                    alignas(4) BYTE pad[24]{};
                    pad[8] = static_cast<BYTE>(x);
                    pad[9] = static_cast<BYTE>(y);
                    use<DWORD>(pad + 20) = 1;
                    check(runStick(pad, base, at(0x967e0f)) == systemSave, "Stick continuation pointer");
                    const int dx = x < -limit ? 1 : x > limit ? 2 : 0;
                    const int dy = y < -limit ? 4 : y > limit ? 8 : 0;
                    check(use<DWORD>(pad + 20) == (1u | ((dx | dy) << 20)) &&
                          pad[8] == static_cast<BYTE>(raw || dx ? x : 0) &&
                          pad[9] == static_cast<BYTE>(raw || dy ? y : 0), "Stick flags and axes");
                }
        }
    }
    extrasMask = saved;
    *end = original;
    FlushInstructionCache(GetCurrentProcess(), end, 1);
    std::puts("PASS 262144 right stick cases");
}

template <auto target>
void stub(DWORD address)
{
    BYTE* code = at(address);
    code[0] = 0xe9;
    use<DWORD>(code + 1) = reinterpret_cast<DWORD>(target) - reinterpret_cast<DWORD>(code + 5);
}

DWORD* __cdecl testEffect(unsigned, ...) {
    static DWORD effect[6]{};
    return effect;
}

void __thiscall clearPage(BYTE*, int, int) {}
void __thiscall setup(BYTE* nativeMenu, int, int, int, int, int, int limit)
{
    check(limit == 7, "Native menu shows up to seven rows at a time");
    use<unsigned>(nativeMenu + 0x164) = limit;
    use<unsigned>(nativeMenu + 0x16c) = 0;
    rows.clear();
    values.clear();
}
void __thiscall parentRow(BYTE*, const char* label, int enabled)
{
    check(enabled == 1, "Extras is selectable in the parent list");
    rows.push_back(label);
}
float __thiscall measure(BYTE*, const char*, float) { return 64.f; }
void __thiscall draw(BYTE*, float*, const char* value, float x, float y, DWORD, float)
{
    check(x > 0 && y > 0, "The heading is on screen");
    heading = value;
}
void __thiscall row(BYTE* nativeMenu, const char* label, const char* value, float, int enabled, int arrows)
{
    check(enabled == 1 && arrows == 1, "Each setting is selectable and has native arrows");
    unsigned& count = use<unsigned>(nativeMenu + 0x16c);
    use<DWORD>(nativeMenu + 0x120 + 4 * count++) = 1;
    rows.push_back(label);
    values.push_back(value);
}
void __thiscall hint(BYTE*, const char* text) { description = text; }
void __thiscall scrollArrows(BYTE*) {}
int __thiscall footer(BYTE* nativeMenu, int, int)
{
    unsigned& selection = use<unsigned>(nativeMenu + 0x160);
    if (hoverRow >= 0)
        selection = static_cast<unsigned>(hoverRow);
    use<DWORD>(at(0xc62f10)) |= mousePress;
    return static_cast<int>(selection);
}
int __cdecl backPressed(DWORD, DWORD, DWORD, DWORD) { return back; }
void __cdecl sound(int, int id, int, int, int, int)
{
    lastSoundId = id;
    if (id == 0x35)
        ++changeSounds;
}
void __cdecl originalPickup() { ++pickupCalls; }
void __cdecl returnToOptions(BYTE* state) { state[0] = 0; }
void __cdecl refreshAudio() { ++audioRefreshes; }
void __cdecl movieVolume(void*, int level) { lastMovieVolume = level; }
void __cdecl resetDisplay(int, int, int, DWORD interval, int fullscreen, int, int)
{
    use<DWORD>(at(0x10bdd34)) = interval;
    use<BYTE>(at(0xc2b7aa)) = static_cast<BYTE>(fullscreen);
}
void __cdecl setFullscreen(int fullscreen)
{
    resetDisplay(0, 0, 0, use<DWORD>(at(0x10bdd34)), fullscreen, 0, 0);
}
void __cdecl setVsync(int value)
{
    use<DWORD>(at(0x10bdd34)) = value ? 1 : 0x80000000;
}
const char* __thiscall lookup(BYTE*, const char* key) { return key; }
const char* __thiscall menuLookup(void* database, const char* key)
{
    return database == at(0xc50170) ? key : "Translated";
}
DWORD __cdecl loadTexture(const char* path, int, int, void*, void*, void*, void*)
{
    return std::strcmp(path, "Title\\jpn_press_Start.fix") == 0;
}
char __thiscall loadDictionary(void** database, const char*)
{
    if (validDictionary)
        database[0] = database;
    return validDictionary;
}
void __thiscall messageSetLanguage(BYTE*, BYTE id) { messageLanguage = id; }
bool __thiscall loadFont(BYTE*, short, short, const char*, BYTE) { ++loadedFonts; return true; }
void __thiscall loadSystemFont(BYTE*) { ++loadedFonts; }
void __thiscall startupFonts(BYTE*) { messageLanguage = systemSave[8]; }
void __cdecl postPresent() {}
void __cdecl reloadOptions() { ++reloadedOptions; }
void __thiscall closeOptions(BYTE*) { ++closedOptions; }
BOOL __cdecl aimOriginal() { return FALSE; }
bool __cdecl reloadOriginal() { return false; }
bool __thiscall weaponCanReload(const BYTE*) { return canReload; }

unsigned attempts, failures;
HRESULT WINAPI fakeCompile(const char*,UINT,const D3DXMACRO*,ID3DXInclude*,const char*,const char*,DWORD flags,
                           ID3DXBuffer**,ID3DXBuffer**,ID3DXConstantTable**)
{
    check(flags == (attempts ? D3DXSHADER_SKIPOPTIMIZATION : 0),"Only a retry may change optimization");
    return attempts++ < failures ? E_FAIL : S_OK;
}
HRESULT WINAPI fakeTexture(IDirect3DDevice9*,const char*,UINT w,UINT h,UINT,DWORD,D3DFORMAT,D3DPOOL,
                           DWORD,DWORD,D3DCOLOR,D3DXIMAGE_INFO*,PALETTEENTRY*,IDirect3DTexture9**)
{
    check(w==256 && h==256,"Startup texture dimensions");
    return attempts++ < failures ? E_FAIL : S_OK;
}
HRESULT WINAPI fakeVertex(IDirect3DDevice9*, const DWORD*, IDirect3DVertexShader9**)
{
    return attempts++ < failures ? D3DERR_DEVICELOST : S_OK;
}
void checkStartup()
{
    auto* first = at(0x94c050);
    auto* last = at(0x97f3d8);
    *last ^= 1;
    check(!startup::prepare(image) && *first==0xe8 && first[1]==0x8d,"Unrecognized sites remain unmodified");
    *last ^= 1;
    check(startup::prepare(image),"Install early graphics recovery on the relocated test image");
    auto target = [](DWORD addr) {
        BYTE* p = at(addr);
        check(*p==0xe8,"Startup call opcode");
        return reinterpret_cast<uintptr_t>(p+5) + use<DWORD>(p+1);
    };
    check(target(0x94c050)==reinterpret_cast<uintptr_t>(startup::texture) &&
          target(0x97f396)==reinterpret_cast<uintptr_t>(startup::compile) &&
          target(0x97f433)==reinterpret_cast<uintptr_t>(startup::compile) &&
          *last==0x56 && target(0x97f3d9)==reinterpret_cast<uintptr_t>(startup::vertex) &&
          last[8]==0x90,"Startup targets and device argument");
    use<decltype(&fakeCompile)>(at(0x1710d14))=fakeCompile;
    use<decltype(&fakeTexture)>(at(0x1710d1c))=fakeTexture;
    uintptr_t methods[92]{};
    methods[91]=reinterpret_cast<uintptr_t>(fakeVertex);
    auto* table=methods;
    auto* device=reinterpret_cast<IDirect3DDevice9*>(&table);
    for (failures=0; failures<=2; ++failures) {
        auto validate=[](HRESULT result) {
            check((failures==2)==FAILED(result) && attempts==(failures ? 2u : 1u),
                  "One retry on failure, no retry on success");
        };
        attempts=0;
        auto* stale = reinterpret_cast<ID3DXBuffer*>(uintptr_t(1));
        validate(startup::compile("x",1,nullptr,nullptr,"main","vs_3_0",0,nullptr,&stale,nullptr));
        check(!stale, "Compiler retries never release a preexisting error pointer");
        attempts=0;
        validate(startup::texture(device,"test",256,256,1,0,D3DFMT_UNKNOWN,D3DPOOL_MANAGED,
                                  0,0,0,nullptr,nullptr,nullptr));
        attempts=0;
        validate(startup::vertex(device,nullptr,nullptr));
    }
    std::puts("PASS re-based graphics startup, normal loads, transient and persistent failures");
}

void load(const std::vector<BYTE>& file)
{
    const auto* dos = reinterpret_cast<const IMAGE_DOS_HEADER*>(file.data());
    const auto* pe = reinterpret_cast<const IMAGE_NT_HEADERS32*>(file.data() + dos->e_lfanew);
    image = static_cast<BYTE*>(VirtualAlloc(nullptr, pe->OptionalHeader.SizeOfImage,
                                           MEM_RESERVE | MEM_COMMIT, PAGE_EXECUTE_READWRITE));
    check(image != nullptr, "Map the verified x86 image");
    std::memcpy(image, file.data(), pe->OptionalHeader.SizeOfHeaders);
    const auto* section = IMAGE_FIRST_SECTION(pe);
    for (unsigned i = 0; i < pe->FileHeader.NumberOfSections; ++i) {
        if (section[i].SizeOfRawData)
            std::memcpy(image + section[i].VirtualAddress, file.data() + section[i].PointerToRawData,
                        section[i].SizeOfRawData);
    }
    const DWORD shift = reinterpret_cast<DWORD>(image) - pe->OptionalHeader.ImageBase;
    const auto& reloc = pe->OptionalHeader.DataDirectory[IMAGE_DIRECTORY_ENTRY_BASERELOC];
    for (DWORD pos = 0; pos < reloc.Size;) {
        auto* block = reinterpret_cast<IMAGE_BASE_RELOCATION*>(image + reloc.VirtualAddress + pos);
        check(block->SizeOfBlock >= sizeof(*block), "Valid relocations");
        const auto* id = reinterpret_cast<const WORD*>(block + 1);
        const unsigned count = (block->SizeOfBlock - sizeof(*block)) / sizeof(*id);
        for (unsigned i = 0; i < count; ++i) {
            if ((id[i] >> 12) == IMAGE_REL_BASED_HIGHLOW)
                use<DWORD>(image + block->VirtualAddress + (id[i] & 0xfff)) += shift;
        }
        pos += block->SizeOfBlock;
    }
}
}

int wmain(int argc, wchar_t** argv)
{
    DynamicMix quiet, combat, dialogue;
    for (unsigned i = 0; i < 100; ++i) {
        quiet.update(.02f, .05f, false, false, false);
        combat.update(.02f, 4.f, false, false, false);
        dialogue.update(.02f, .05f, false, true, true);
    }
    check(quiet.gains[0] > .99f && combat.gains[0] < quiet.gains[0],
          "Sustained effects get headroom while quiet exploration keeps its level");
    check(dialogue.gains[1] < combat.gains[1] && dialogue.gains[3] == 1,
          "Dialogue takes priority over music at the native speech level");
    const float beforeRelease = dialogue.gains[1];
    dialogue.update(.02f, 0, false, false, false);
    check(dialogue.gains[1] >= beforeRelease && dialogue.gains[1] - beforeRelease < .01f,
          "Ending dialogue does not suddenly restore the music");
    DynamicMix fast, slow;
    for (unsigned i = 0; i < 100; ++i)
        fast.update(.01f, 3.f, false, true, true);
    for (unsigned i = 0; i < 25; ++i)
        slow.update(.04f, 3.f, false, true, true);
    check(std::abs(fast.gains[1] - slow.gains[1]) < .02f,
          "Mix cadence is stable across update rates");

    check(argc == 2, "Pass the patched game executable from the release");
    std::ifstream in(std::filesystem::path(argv[1]), std::ios::binary);
    check(bool(in), "Read the verified executable");
    const std::vector<BYTE> file{std::istreambuf_iterator<char>(in), {}};
    load(file);
    checkStartup();

    wchar_t folder[MAX_PATH], ini[MAX_PATH];
    check(GetTempPathW(MAX_PATH, folder) && GetTempFileNameW(folder, L"re4", 0, ini) && DeleteFileW(ini),
          "Reserve a temporary game directory");
    const std::filesystem::path testDirectory(ini);
    const auto iniFile = testDirectory / L"Bin32" / L"dinput8.ini";
    check(iniFile.native().size() < std::size(ini), "Temporary settings path fits");
    std::filesystem::create_directories(iniFile.parent_path());
    std::wcscpy(ini, iniFile.c_str());
#ifdef ELP_PS_HID
    // Exercise the original calling conventions with an absent optional HID runtime.
    use<decltype(&nativePadRead)>(at(0x1710ca8))=[](DWORD i,XINPUT_STATE* s) WINAPI -> DWORD {
        *s={}; s->dwPacketNumber=900+i; return ERROR_SUCCESS;
    };
    use<decltype(&nativePadWrite)>(at(0x1710ca4))=[](DWORD i,XINPUT_VIBRATION* v) WINAPI -> DWORD {
        return 800+i+v->wRightMotorSpeed;
    };
    use<decltype(&nativePadCaps)>(at(0x1710cac))=[](DWORD i,DWORD flags,XINPUT_CAPABILITIES*) WINAPI -> DWORD {
        return 700+i+flags;
    };
#endif
    check(installExtras(image, ini, INVALID_HANDLE_VALUE), "Install on the re-based image");
    {
        auto status = reinterpret_cast<int (__cdecl*)(unsigned)>(at(0x97a830));
        using State = HRESULT (WINAPI*)(void*,DWORD*);
        State methods[4]{};
        auto* table = methods;
        auto& cue = use<void*>(at(0x127b898));
        auto& live = use<DWORD>(at(0x127b89c));
        auto& tag = use<DWORD>(at(0x127b8a4));
        live = 1;
        tag = 0;
        cue = &table;
        check(status(0) == -1 && !cue, "Retired cue with a missing GetState is detached");
        cue = &table;
        methods[2] = [](void*, DWORD* out) WINAPI -> HRESULT { *out = 4; return S_OK; };
        check(status(0) == 4 && cue == &table, "Valid cue uses native output storage");
        methods[2] = [](void*, DWORD*) WINAPI -> HRESULT { return E_FAIL; };
        check(status(0) == -1 && cue == &table, "Ordinary failures keep native cleanup");
        cue = nullptr;
        live = 0;
        check(status(0) == -1, "Empty slot skips the method call");
        static HANDLE reading = CreateEventW(nullptr,TRUE,FALSE,nullptr);
        static HANDLE resume = CreateEventW(nullptr,TRUE,FALSE,nullptr);
        static HANDLE stopping = CreateEventW(nullptr,TRUE,FALSE,nullptr);
        static LONG destroyed;
        check(reading && resume && stopping, "Cue concurrency events");
        struct Methods {
            State prefix[2];
            State query;
            HRESULT (WINAPI *destroy)(void*);
        } callbacks{{}, [](void*, DWORD* out) WINAPI -> HRESULT {
            SetEvent(reading);
            check(WaitForSingleObject(resume,3000)==WAIT_OBJECT_0, "Cue read released");
            *out = 4;
            return S_OK;
        }, [](void*) WINAPI -> HRESULT {
            check(!use<void*>(at(0x127b898)), "Cue detached before Destroy");
            InterlockedIncrement(&destroyed);
            return S_OK;
        }};
        auto* vtable = &callbacks;
        cue = &vtable;
        live = 1;
        HANDLE threads[] = {
            CreateThread(nullptr,0,[](void*) WINAPI -> DWORD {
                return reinterpret_cast<int (__cdecl*)(unsigned)>(at(0x97a830))(0);
            },nullptr,0,nullptr), nullptr
        };
        check(WaitForSingleObject(reading,3000)==WAIT_OBJECT_0, "Native query in progress");
        threads[1] = CreateThread(nullptr,0,[](void*) WINAPI -> DWORD {
            SetEvent(stopping);
            reinterpret_cast<void (__cdecl*)(BYTE*)>(at(0x97b310))(at(0x127b890));
            return 0;
        },nullptr,0,nullptr);
        check(WaitForSingleObject(stopping,3000)==WAIT_OBJECT_0 &&
              WaitForSingleObject(threads[1],40)==WAIT_TIMEOUT && !destroyed,
              "Destroy waits for live GetState");
        SetEvent(resume);
        DWORD result = 0;
        check(WaitForMultipleObjects(2,threads,TRUE,3000)==WAIT_OBJECT_0 &&
              GetExitCodeThread(threads[0],&result) && result==4 && destroyed==1 && !live && !cue,
              "Concurrent menu cleanup completes once");
        for (auto h : {threads[0],threads[1],reading,resume,stopping}) CloseHandle(h);
        DWORD index=0;
        cue = &table;
        check(queryCueStatus(&vtable,&index)==S_OK && index==0 && cue==&table,
              "Stale reader cannot trigger native destruction of its successor");
        stub<testEffect>(0x402bb7);
        stub<testEffect>(0x40c540);
        FlushInstructionCache(GetCurrentProcess(), image, 0x1388000);
        const auto active = reinterpret_cast<int (__cdecl*)(unsigned)>(at(0x97a700));
        const auto byTag = reinterpret_cast<int (__cdecl*)(unsigned,unsigned)>(at(0x97a790));
        use<WORD>(at(0x127b894))=0;
        use<WORD>(at(0x127b8a0))=0;
        live=1;
        tag=0;
        methods[2] = [](void*, DWORD* out) WINAPI -> HRESULT { *out = 8; return S_OK; };
        check(active(0)==1 && byTag(0,0)==1 && byTag(0,1)==0, "Both activity readers retain native filters");
        methods[2] = [](void*, DWORD* out) WINAPI -> HRESULT { *out = 32; return S_OK; };
        check(active(0)==0 && byTag(0,0)==0 && status(0)==32 &&
              reinterpret_cast<int (__cdecl*)(unsigned)>(at(0x97aed0))(0)==1, "Stopped state retains native bits");
        cue=nullptr;
        check(active(0)==0 && byTag(0,0)==0, "Empty slots remain inactive");
        live=0;
        cue = nullptr;
        check(reinterpret_cast<int (__cdecl*)(unsigned)>(at(0x97aed0))(0)==1, "Secondary state path");
        std::puts("PASS concurrent cue cleanup, missing callback and stale reader during menu reload");
    }
#ifdef ELP_PS_HID
    XINPUT_STATE slotState{};
    XINPUT_VIBRATION vibration{1,2};
    XINPUT_CAPABILITIES caps{};
    for (DWORD i=0; i<4; ++i) {
        check(!reinterpret_cast<decltype(&nativePadRead)>(at(0xa6b190))(i,&slotState) &&
              slotState.dwPacketNumber==900+i, "Read delegates to the original XInput slot");
        check(reinterpret_cast<decltype(&nativePadWrite)>(at(0xa6b18a))(i,&vibration)==802+i,
              "Feedback delegates to the original XInput slot");
        check(reinterpret_cast<decltype(&nativePadCaps)>(at(0xa6b196))(i,1,&caps)==701+i,
              "Capability requests preserve flags and slot");
    }
    std::puts("PASS re-based XInput calls on four slots without the optional runtime");
#endif
    use<BYTE*>(at(0xc66cec)) = menu;
    use<BYTE*>(at(0xc06f3c)) = work;
    use<BYTE*>(at(0xc06f40)) = systemSave;
    checkStick();
    use<BYTE>(at(0xc06f39)) = 0;
    use<BYTE>(at(0xc2b7aa)) = 0;
    work[0x4fa3] = 1;
    stub<clearPage>(0x40ce9b);
    stub<setup>(0x4028e2);
    stub<parentRow>(0x407851);
    stub<measure>(0x4074d2);
    stub<draw>(0x408a35);
    stub<row>(0x4013ca);
    stub<hint>(0x4024b4);
    stub<scrollArrows>(0x40c80b);
    stub<footer>(0x40aa2e);
    stub<backPressed>(0x4065c3);
    stub<sound>(0x40adc1);
    stub<returnToOptions>(0x740320);
    stub<refreshAudio>(0x401938);
    stub<movieVolume>(0xa13370);
    stub<resetDisplay>(0x93a320);
    stub<setFullscreen>(0x403d73);
    stub<setVsync>(0x93a7c0);
    stub<lookup>(0x4254f0);
    stub<aimOriginal>(0x682ef0);
    stub<reloadOriginal>(0x67c9a0);
    stub<originalPickup>(0x407649);
    *at(0x62a612) = 0xc3;
    FlushInstructionCache(GetCurrentProcess(), image, 0x1388000);

    BYTE* state = at(0xc7987c);
    DWORD& pressed = use<DWORD>(at(0xc62f10));
    DWORD& repeated = use<DWORD>(at(0xc62f28));
    unsigned& selectedRow = use<unsigned>(menu + 0x160);
    constexpr DWORD up = 0x01000000, down = 0x02000000;
    constexpr DWORD left = 0x08000000, right = 0x04000000, confirm = 0x80000000;
    const auto pickup = reinterpret_cast<void (*)()>(at(0x62a60d));
    constexpr const char* headings[]{"追加設定", "EXTRAS", "EXTRAS", "EXTRAS", "EXTRAS",
                                    "EXTRAS", "額外設定", "额外设置", "EXTRA"};
    constexpr const char* lastRow[]{
        "アシュリーの鎧の音を消す", "QUIET ASHLEY ARMOR", "QUIET ASHLEY ARMOR",
        "ASHLEYS RÜSTUNG LEISE", "ARMURE D’ASHLEY SILENCIEUSE",
        "SILENCIAR ARMADURA DE ASHLEY", "消除艾許莉盔甲聲", "消除阿什莉盔甲声",
        "ARMATURA DI ASHLEY SILENZIOSA",
    };
    constexpr const char* soundTitles[]{
        "サウンド", "SOUND", "SOUND", "TON", "SON", "SONIDO", "聲音", "声音", "AUDIO",
    };
    constexpr const char* dynamicNames[]{
        "ダイナミック音量", "DYNAMIC VOLUME", "DYNAMIC VOLUME", "DYNAMISCHE LAUTSTÄRKE", "VOLUME DYNAMIQUE",
        "VOLUMEN DINÁMICO", "動態音量", "动态音量", "VOLUME DINAMICO",
    };
    constexpr const char* enabledValues[]{"オン", "ON", "ON", "EIN", "OUI", "SÍ", "開", "开", "SÌ"};
    constexpr const char* disabledValues[]{"オフ", "OFF", "OFF", "AUS", "NON", "NO", "關", "关", "NO"};
    constexpr const char* languageTitles[]{"言語設定", "LANGUAGES", "LANGUAGES", "SPRACHEN", "LANGUES",
                                           "IDIOMAS", "語言設定", "语言设置", "LINGUE"};
    for (unsigned locale = 0; locale < std::size(headings); ++locale) {
        systemSave[8] = static_cast<BYTE>(locale);
        use<unsigned>(menu + 0x16c) = 4;
        rows.clear();
        extrasAppendRow();
        check(rows.size() == 3 && std::strcmp(rows[0], headings[locale]) == 0 &&
              std::strcmp(rows[1], soundTitles[locale]) == 0 && std::strcmp(rows[2], languageTitles[locale]) == 0,
              "Translated Options entries");
        check(std::strlen(extrasEntranceHint(4)) > 5 && std::strlen(extrasEntranceHint(5)) > 5,
              "Localized entry hints");
        extrasEnter(4);
        check(state[0] == 1 && state[1] == 5, "Separate native submenu");
        const LONG before = extrasMask;
        pressed = confirm;
        extrasFrame(state);
        check(extrasMask == before, "The press that enters Extras does not toggle the first option");
        check(rows.size() == extrasCount && values.size() == extrasCount &&
              std::strcmp(heading, headings[locale]) == 0 && std::strcmp(rows.back(), lastRow[locale]) == 0,
              "Every language has an upper-case heading and complete Extras entries");
        check(values[0] == enabledValues[locale] && values[3] == disabledValues[locale] &&
              std::strlen(description) > 5,
              "Each language has distinct switch values and a description");
        extrasEnter(5);
        extrasFrame(state);
        check(state[1] == 6 && rows.size() == 5 && values[0] == "100%" &&
              std::strcmp(heading, soundTitles[locale]) == 0 &&
              std::strcmp(rows.back(), dynamicNames[locale]) == 0, "Sound and dynamic setting are localized");

        extrasEnter(6);
        extrasFrame(state);
        check(state[1] == 7 && rows.size() == 2 && !std::strcmp(heading, languageTitles[locale]) &&
              std::strlen(languageLabels(locale).subtitlesHint) > 5, "Language and subtitle rows are localized");
        for (unsigned id : gameLanguages)
            check(*languageLabels(locale).names[languageIndex(id)] != '\0', "All locale names are available");

        rows.clear();
        values.clear();
        selectedRow = 0;
        use<unsigned>(menu + 0x16c) = 0;
        nativeVideoRows(menu, nullptr, nullptr, 0.f, 1, 1);
        const auto& native = nativeOptionLabels(locale);
        check(rows.size() == 2 && std::strcmp(rows[0], native.displayMode) == 0 &&
              std::strcmp(rows[1], native.vsync) == 0 && values[0] == native.modes[2],
              "Localized display mode and VSync render in adjacent rows");
        nativeControlRows();
        check(rows.size() == 6 && std::strcmp(rows[2], native.controls[0]) == 0 &&
              std::strcmp(rows[5], native.controls[3]) == 0 && values[2] == "100%" &&
              std::strcmp(nativeControlHint(nullptr, 5, nullptr), native.controlHints[3]) == 0,
              "The four localized controls append to the native page");
        check(std::strcmp(nativeControlHint(nullptr, 0, "original hint"), "original hint") == 0 &&
              *nativeControlHint(nullptr, 1, nullptr) == '\0',
              "Controls preserves stock hints and handles a missing hint safely");
    }
    for (const wchar_t* filename : {L"text/JAPANESE_WIN32.dct", L"text/ITALIAN_WIN32.dct",
                                    L"SS/jpn/title.dat.lfs", L"SS/jpn/option.dat.lfs",
                                    L"SS/ita/title.dat.lfs", L"SS/ita/option.dat.lfs",
                                    L"Font/common_j.fnt.lfs", L"Font/system_j.fnt.lfs", L"Font/common_p.fnt.lfs"}) {
        const auto path = testDirectory / L"BIO4" / filename;
        std::filesystem::create_directories(path.parent_path());
        std::ofstream(path).put(' ');
    }
    stub<postPresent>(0x407fdb);
    stub<loadDictionary>(0x4263f0);
    stub<menuLookup>(0x4254f0);
    stub<startupFonts>(0x7189b0);
    stub<messageSetLanguage>(0x716690);
    stub<loadFont>(0x716820);
    stub<loadSystemFont>(0x716e20);
    stub<reloadOptions>(0x6ad2e0);
    stub<closeOptions>(0x740260);
    stub<loadTexture>(0x40b8e8);
    use<void*>(at(0xc5016c)) = at(0xc50170);
    use<BYTE>(at(0xc79a99)) = 1;
    systemSave[8] = 5;
    extrasEnter(6);
    pressed = confirm;
    extrasFrame(state);
    pressed = right;
    extrasFrame(state);
    extrasFrame(state);
    check(systemSave[8] == 5 && values[0] == "ITALIANO", "Preview has no effect on the active language");
    // Go back one selection so the confirmation applies Italian.
    pressed = left;
    extrasFrame(state);
    pressed = confirm;
    extrasFrame(state);
    check(systemSave[8] == 5, "Resource reload is scheduled after the frame");
    const auto present = reinterpret_cast<void (*)()>(at(0x65510a));
    *at(0x65510f) = 0xc3;
    FlushInstructionCache(GetCurrentProcess(), image, 0x1388000);
    present();
    check(systemSave[8] == 8 && messageLanguage == 8 && work[0x4fa3] == 1 && !loadedFonts,
          "A Latin language switch updates messages and preserves the gameplay variant");
    auto localized = reinterpret_cast<const char* (__thiscall*)(void*, const char*)>(at(0x403b75));
    check(std::strcmp(localized(at(0xc50170), "original text"), "Translated") == 0,
          "Native shared text queries use the new dictionary");
    check(GetPrivateProfileIntW(L"LANGUAGE", L"GameLanguage", -1, ini) == 8,
          "Only a successfully loaded language is persisted");
    const auto platformLocale = reinterpret_cast<char (*)()>(at(0x4088c3));
    check(platformLocale() == 6, "Native language-dependent artwork uses the selected locale");
    systemSave[8] = 2;
    const auto startup = reinterpret_cast<void (__thiscall*)(BYTE*)>(at(0x405592));
    startup(at(0xc17830));
    check(systemSave[8] == 8 && messageLanguage == 8, "Startup restores the saved language before loading fonts");
    systemSave[8] = 2;
    setMessageLanguage(at(0xc17830), 2);
    check(systemSave[8] == 8 && messageLanguage == 8, "Loading a saved game respects the override");

    validDictionary = false;
    requestGameLanguage(0);
    present();
    check(languageChangeFailed() && systemSave[8] == 8 && !loadedFonts,
          "A failed dictionary load keeps the live language and font");
    validDictionary = true;
    requestGameLanguage(0);
    present();
    check(systemSave[8] == 0 && messageLanguage == 0 && loadedFonts == 2 &&
              !use<DWORD>(work + 0x54) && !reloadedOptions,
          "Japanese fonts load without resetting the current game or replacing open option assets");
    check(loadLanguageTexture("Title\\usa_press_Start.fix", 1, 1, nullptr, nullptr, nullptr, nullptr) == 1,
          "Japanese title artwork is selected from the installed assets");
    use<BYTE>(at(0xc79a99)) = 0;
    present();
    present();
    check(reloadedOptions == 1, "Native option assets refresh once after the page closes");

    use<BYTE>(at(0xc79a99)) = 1;
    use<DWORD>(work + 0x5024) = 0x8000;
    extrasEnter(6);
    pressed = 0;
    extrasFrame(state);
    pressed = left;
    extrasFrame(state);
    const auto beforeReload = changeSounds;
    pressed = confirm;
    extrasFrame(state);
    check(changeSounds == beforeReload, "No new confirmation cue during title teardown");
    present();
    check(closedOptions == 1 && use<DWORD>(work + 0x54) == 0x04000000,
          "The title path requests the native in-process reload");
    use<DWORD>(work + 0x5024) = 0;
    use<DWORD>(work + 0x54) = 0;
    use<BYTE>(at(0xc79a99)) = 0;
    extrasEnter(6);
    pressed = 0;
    extrasFrame(state);
    selectedRow = 1;
    pressed = left;
    extrasFrame(state);
    check(!subtitlesEnabled() && GetPrivateProfileIntW(L"LANGUAGE", L"Subtitles", -1, ini) == 0,
          "Languages disables the original subtitle setting and stores it");
    const auto videoSubtitles = reinterpret_cast<char (*)(char)>(at(0x4036d4));
    check(videoSubtitles(1) && subtitlesEnabled() &&
              GetPrivateProfileIntW(L"LANGUAGE", L"Subtitles", -1, ini) == 1,
          "The existing subtitle setting shares persistence and live state");
    back = true;
    pressed = 0;
    extrasFrame(state);
    check(state[0] == 0 && selectedRow == 6, "Back returns to Options on Languages");
    back = false;

    systemSave[8] = 5;
    extrasEnter(4);
    pressed = 0;
    extrasFrame(state);
    pressed = up;
    extrasFrame(state);
    check(selectedRow == extrasCount - 1, "Native selection wraps up to the last row");
    pressed = down;
    extrasFrame(state);
    check(selectedRow == 0, "Native selection wraps down to the first row");
    pickup();
    check(pickupCalls == 0, "The enabled pickup hook skips the opaque background");
    wchar_t value[12];
    for (unsigned i = 0; i < extrasCount; ++i) {
        if (i) {
            pressed = down;
            extrasFrame(state);
            check(selectedRow == i, "Native selection advances despite the footer returning the old row");
        }
        const auto& setting = extrasSettings[i];
        const LONG bit = 1L << i;
        const unsigned before = changeSounds;
        pressed = setting.defaultEnabled ? left : right;
        repeated = pressed;
        extrasFrame(state);
        if (i == 0) {
            pickup();
            check(pickupCalls == 1, "Turning pickup transparency off restores the original draw call");
        }
        pressed = 0;
        extrasFrame(state);
        extrasFrame(state);
        check(((extrasMask & bit) != 0) != setting.defaultEnabled && changeSounds == before + 1,
              "Holding an arrow changes each selected effect once");
        GetPrivateProfileStringW(setting.section, setting.key, L"missing", value, std::size(value), ini);
        check(std::wcscmp(value, setting.defaultEnabled ? L"false" : L"true") == 0,
              "Each saved value matches the switch");
        repeated = 0;
        pressed = confirm;
        extrasFrame(state);
        check(((extrasMask & bit) != 0) == setting.defaultEnabled,
              "Confirm toggles the selected effect");
    }
    pickup();
    check(pickupCalls == 1, "Re-enabling the switch changes the live pickup hook again");

    hoverRow = 3;
    mousePress = 0;
    pressed = 0;
    extrasFrame(state);
    check(selectedRow == 3 && (extrasMask & 8) == 0, "Native mouse hover selects without activation");
    mousePress = right;
    extrasFrame(state);
    check((extrasMask & 8) != 0, "The native mouse arrow activates the hovered option");
    mousePress = confirm;
    pressed = 0;
    extrasFrame(state);
    check((extrasMask & 8) == 0, "A native confirm click toggles the hovered option");

    hoverRow = -1;
    mousePress = 0;
    const auto knife = reinterpret_cast<void (*)(int,int,int,int,int,int)>(
        reinterpret_cast<uintptr_t>(&shimKnife));
    knife(1, 3, 0, 0, 0, 0);
    check(lastSoundId == 3, "The original knife audio is preserved when disabled");
    selectedRow = static_cast<unsigned>(Option::GameCubeKnife);
    pressed = right;
    extrasFrame(state);
    knife(1, 3, 0, 0, 0, 0);
    check(lastSoundId == 85, "The GameCube toggle sends the authored knife sound to the mixer");
    pressed = left;
    extrasFrame(state);
    pressed = 0;
    back = true;
    extrasFrame(state);
    check(state[0] == 0 && use<unsigned>(menu + 0x160) == 4, "Back returns to Options on Extras");

    // Exercise the patched native volume entry and the sound page together.
    back = false;
    extrasEnter(5);
    extrasFrame(state);
    const auto nativeVolume = reinterpret_cast<void (*)(int, short)>(at(0x402edc));
    nativeVolume(0x3c, 127);
    auto* buses = reinterpret_cast<short*>(at(0x123f904));
    check(buses[0] == 127 * 256 && buses[1] == buses[0], "Default mixer preserves native levels");
    pressed = down;
    extrasFrame(state);
    pressed = left;
    extrasFrame(state);
    const auto musicLevel = static_cast<short>(std::lround(127 * 256 * .95f));
    check(volumeOption(1) == 95 && buses[0] == musicLevel && buses[2] == buses[0] &&
          buses[1] == 127 * 256 && audioRefreshes == 1, "Music level affects both music buses only");
    nativeVolume(0x04, 64);
    check(buses[0] == std::lround(64 * 256 * .95f) && buses[2] == musicLevel,
          "Native fades pass through the selected fader");
    nativeVolume(0x3c, 127);
    selectedRow = volumeCount;
    pressed = right;
    extrasFrame(state);
    check(dynamicVolumeEnabled() && selectedRow == 0, "Enable dynamic volume from its own row");
    pressed = 0;
    extrasFrame(state);
    check(rows.size() == 1 && values[0] == "SÍ", "Dynamic volume hides the manual settings");
    work[0x20] = 3;
    use<DWORD>(work + 0x501c) = 0x00800000;
    const unsigned beforeMixRefresh = audioRefreshes;
    // One sleep can land before the mixer's 20 ms interval on a coarse timer.
    const DWORD mixStart = GetTickCount();
    do {
        Sleep(10);
        updateDynamicVolume();
    } while (audioRefreshes == beforeMixRefresh && GetTickCount() - mixStart < 250);
    check(buses[1] < 127 * 256 && audioRefreshes > beforeMixRefresh, "Dynamic mode updates the live native mix");
    setMovieVolume(nullptr, -100);
    check(lastMovieVolume == -100, "Dynamic mode preserves dialogue headroom in movies");
    pressed = left;
    extrasFrame(state);
    pressed = 0;
    extrasFrame(state);
    check(!dynamicVolumeEnabled() && rows.size() == 5 && values[1] == "95%" &&
          buses[0] == musicLevel && buses[1] == 127 * 256, "Turning dynamic off restores the manual mix");
    check(saveVolumeOption(0, 0), "Master can be set to zero");
    setMovieVolume(nullptr, -100);
    check(buses[0] == 0 && buses[1] == 0 && buses[2] == 0 && buses[3] == 0 && lastMovieVolume == -960,
          "Zero master mutes all buses and safely lowers movie audio");
    GetPrivateProfileStringW(L"AUDIO", L"VolumeBGM", L"missing", value, std::size(value), ini);
    check(std::wcscmp(value, L"95") == 0, "Dynamic mode leaves the saved manual levels intact");
    back = true;
    extrasFrame(state);
    check(state[0] == 0 && selectedRow == 5, "Back returns to Options on Sound");
    state[0] = state[1] = 1;
    selectedRow = 2;
    pressed = right;
    check(nativeControlAdjust(menu) && controllerSensitivity() == 110, "The controller slider adjusts live");
    check(optionAimScale() == use<double>(at(0xb107f0)), "Mouse aim keeps its native speed");
    use<DWORD>(at(0xc06f44)) = 2;
    check(optionAimScale() < use<double>(at(0xb107f0)), "Controller aim uses the slider");
    const auto sprint = static_cast<unsigned>(Option::SprintToggle);
    selectedRow = 3;
    check(nativeControlAdjust(menu) && (extrasMask & (1L << sprint)), "Controls saves the sprint toggle");
    check(optionSprint(0x41) == 0x41 && optionSprint(0x01) == 0x41 &&
          optionSprint(0x41) == 0x01 && optionSprint(0x01) == 0x01,
          "Sprint latches and releases on successive taps");
    selectedRow = 4;
    check(nativeControlAdjust(menu) && (extrasMask & (1L << static_cast<unsigned>(Option::ReloadWithoutAim))),
          "Reload without aiming saves from Controls");
    use<BYTE*>(at(0xc57054)) = player;
    use<BYTE*>(player + 0x7d8) = weaponHolder;
    use<void***>(weaponHolder + 0x34) = &weapon;
    weaponMethods[0x4c / sizeof(void*)] = reinterpret_cast<void*>(&weaponCanReload);
    use<DWORD>(at(0xc06f44)) = 0;
    use<DWORD>(at(0xc62f08)) = 0x20;
    const auto aimKey = reinterpret_cast<BOOL (*)()>(at(0x40a08d));
    const auto reloadKey = reinterpret_cast<bool (*)()>(at(0x40ad94));
    check(aimKey() && reloadKey(), "Keyboard reload uses the native aim and reload routines");
    use<DWORD>(at(0xc06f44)) = 2;
    use<DWORD>(at(0xc62f08)) = 0x40000000;
    use<BYTE>(at(0xc50302)) = 0;
    check(aimKey() && reloadKey(), "Controller reload uses the alternate button");
    use<BYTE>(at(0xc50302)) = 1;
    check(!aimKey() && !reloadKey(), "Contextual button prompts keep priority");
    use<BYTE>(at(0xc50302)) = 0;
    canReload = false;
    check(!aimKey() && !reloadKey(), "A weapon that cannot reload keeps its native behavior");
    selectedRow = 5;
    check(nativeControlAdjust(menu) && (extrasMask & (1L << static_cast<unsigned>(Option::KeyboardFlip))),
          "Keyboard item flipping saves from Controls");

    BYTE fullscreen{};
    nativeVideoAdjust(1, &fullscreen);
    check(fullscreen && displayMode(fullscreen) == 0, "Windowed cycles into fullscreen");
    nativeVideoAdjust(1, &fullscreen);
    check(!fullscreen && displayMode(fullscreen) == 1, "Fullscreen cycles into borderless");
    nativeVideoAdjust(1, &fullscreen);
    check(!fullscreen && displayMode(fullscreen) == 2, "Borderless cycles into windowed");
    pressed = left;
    nativeVideoAdjust(2, &fullscreen);
    check(!vsyncEnabled() && optionStartupInterval(1) == 0x80000000, "VSync Off applies to startup and the renderer");
    pressed = right;
    nativeVideoAdjust(2, &fullscreen);
    check(vsyncEnabled() && optionStartupInterval(0x80000000) == 1, "VSync On applies to startup and the renderer");
    std::filesystem::remove_all(testDirectory);
    std::puts("PASS language switching, subtitles, Extras, Sound, Controls, display modes, VSync and saved settings");
}
