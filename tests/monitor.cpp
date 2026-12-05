
#include <windows.h>
#include <d3d9.h>

#include <algorithm>
#include <array>
#include <cstdio>
#include <cstdint>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <stdexcept>
#include <string>
#include <vector>

static_assert(sizeof(DEVMODEW) == 220);
static_assert(offsetof(DEVMODEW, dmSize) == 68);
static_assert(offsetof(DEVMODEW, dmDisplayFrequency) == 184);
static_assert(sizeof(MONITORINFOEXW) == 104);

extern "C" void run_live_label(void* target, unsigned setting);
extern "C" void run_mode(void* target, D3DDISPLAYMODE* saved, const D3DDISPLAYMODE* candidate,
                         unsigned width, unsigned height, unsigned preferHz);
extern "C" unsigned run_desktop_profile(void* target, void* graphics);

asm(R"(
.text
.globl _run_live_label
_run_live_label:
    pushl %ebp
    movl %esp, %ebp
    subl $0x10c, %esp
    movl 12(%ebp), %ecx
    movl %ecx, -0x10c(%ebp)
    call *8(%ebp)
    leave
    ret
.globl _run_mode
_run_mode:
    pushl %ebp
    movl %esp, %ebp
    subl $0x28, %esp
    pushl %ebx
    pushl %esi
    movl 12(%ebp), %esi
    movl 16(%ebp), %eax
    movl 0(%eax), %edx
    movl %edx, -0x14(%ebp)
    movl 4(%eax), %edx
    movl %edx, -0x10(%ebp)
    movl 8(%eax), %edx
    movl %edx, -0x0c(%ebp)
    movl 12(%eax), %edx
    movl %edx, -8(%ebp)
    movl 28(%ebp), %edx
    movl %edx, -0x28(%ebp)
    movl 8(%ebp), %eax
    pushl 12(%ebp)
    pushl 24(%ebp)
    pushl 20(%ebp)
    call _rank_entry
    addl $12, %esp
    popl %esi
    popl %ebx
    leave
    ret
_rank_entry:
    pushl %ebp
    movl %esp, %ebp
    subl $0x28, %esp
    movl (%ebp), %ecx
    movl -0x14(%ecx), %edx
    movl %edx, -0x14(%ebp)
    movl -0x10(%ecx), %edx
    movl %edx, -0x10(%ebp)
    movl -0x0c(%ecx), %edx
    movl %edx, -0x0c(%ebp)
    movl -8(%ecx), %edx
    movl %edx, -8(%ebp)
    movl -0x28(%ecx), %edx
    movl %edx, -0x28(%ebp)
    call *%eax
    leave
    ret
.globl _run_desktop_profile
_run_desktop_profile:
    pushl %ebp
    movl %esp, %ebp
    subl $0x28, %esp
    pushl %edi
    movl 12(%ebp), %edi
    call *8(%ebp)
    popl %edi
    leave
    ret
)");

static uintptr_t image;
static unsigned now = 1000;
static unsigned gpuHz = 180;
static unsigned winHz = 120;
static bool winQuery = true;
static uintptr_t activeMonitor = 2;
static unsigned nativeQueries = 0;
static unsigned videoBudget = 256 * 1024 * 1024;
static unsigned limit = UINT32_MAX;
static std::vector<unsigned> attempts;

static constexpr uint32_t game = 0xd00000;
static constexpr uint32_t systemOptions = 0xd09000;
static constexpr uint32_t stringBuffer = 0xc7a130;

static void* at(uint32_t va) {
    return reinterpret_cast<void*>(image + va - 0x400000);
}
template <class T> static void set(uint32_t va, T value) {
    std::memcpy(at(va), &value, sizeof(value));
}
static void code(std::ifstream& file, uint32_t va, size_t size) {
    file.seekg(va - 0x401000 + 0x400);
    if (!file.read(static_cast<char*>(at(va)), size)) throw std::runtime_error("Cannot read code");
}
static void* call_target(uint32_t va) {
    int32_t rel;
    std::memcpy(&rel, at(va + 1), 4);
    return at(va + 5 + rel);
}

static DWORD WINAPI fake_tick() { return now; }
static HMODULE WINAPI fake_module(LPCSTR name) {
    return std::strcmp(name, "user32.dll") ? nullptr : reinterpret_cast<HMODULE>(1);
}
static HMONITOR WINAPI fake_monitor(HWND hwnd, DWORD flags) {
    if (hwnd != reinterpret_cast<HWND>(3) || flags != MONITOR_DEFAULTTONEAREST) return nullptr;
    return reinterpret_cast<HMONITOR>(activeMonitor);
}
static BOOL WINAPI fake_info(HMONITOR monitor, MONITORINFOEXW* info) {
    if (!winQuery || reinterpret_cast<uintptr_t>(monitor) != activeMonitor ||
        info->cbSize != sizeof(MONITORINFOEXW)) return FALSE;
    info->szDevice[0] = L'A' + static_cast<wchar_t>(activeMonitor);
    info->szDevice[1] = L'\0';
    return TRUE;
}
static BOOL WINAPI fake_settings(const wchar_t* name, DWORD index, DEVMODEW* mode) {
    if (!winQuery || index != ENUM_CURRENT_SETTINGS || mode->dmSize != sizeof(DEVMODEW) ||
        mode->dmDriverExtra != 0 || name[0] != L'A' + activeMonitor) return FALSE;
    ++nativeQueries;
    mode->dmDisplayFrequency = winHz;
    return TRUE;
}
static uintptr_t WINAPI fake_proc(HMODULE module, LPCSTR name) {
    if (module != reinterpret_cast<HMODULE>(1)) return 0;
    if (!std::strcmp(name, "MonitorFromWindow")) return reinterpret_cast<uintptr_t>(&fake_monitor);
    if (!std::strcmp(name, "GetMonitorInfoW")) return reinterpret_cast<uintptr_t>(&fake_info);
    if (!std::strcmp(name, "EnumDisplaySettingsW")) return reinterpret_cast<uintptr_t>(&fake_settings);
    return 0;
}
static HRESULT WINAPI fake_display(void*, unsigned chain, D3DDISPLAYMODE* mode) {
    if (chain || !gpuHz) return D3DERR_INVALIDCALL;
    *mode = {1920, 1200, gpuHz, D3DFMT_A2R10G10B10};
    return D3D_OK;
}
static unsigned WINAPI fake_budget(void*) { return videoBudget; }
static HRESULT WINAPI fake_buffer(void*, unsigned size, unsigned usage, unsigned format,
                                  unsigned pool, void** result, void*) {
    if (usage != 0x208 || (format != 0 && format != 0x66) || pool != 0)
        return E_INVALIDARG;
    attempts.push_back(size);
    if (size > limit) return E_OUTOFMEMORY;
    *result = reinterpret_cast<void*>(5);
    return S_OK;
}

static std::string label(unsigned language, unsigned setting = 0) {
    set(systemOptions + 8, static_cast<uint8_t>(language));
    run_live_label(at(0x7450b2), setting);
    return static_cast<const char*>(at(stringBuffer));
}

const std::array<std::array<const char8_t*, 2>, 9> labels{{
    {u8"モニター %u Hz", u8"モニター自動"},
    {u8"Monitor at %u Hz", u8"Auto monitor"},
    {u8"Monitor at %u Hz", u8"Auto monitor"},
    {u8"Monitor mit %u Hz", u8"Monitor automatisch"},
    {u8"Moniteur à %u Hz", u8"Moniteur automatique"},
    {u8"Monitor a %u Hz", u8"Monitor automático"},
    {u8"顯示器 %u Hz", u8"顯示器自動"},
    {u8"显示器 %u Hz", u8"显示器自动"},
    {u8"Monitor a %u Hz", u8"Monitor automatico"}
}};

int wmain(int argc, wchar_t** argv) {
    if (argc != 2) return 1;
    std::ifstream exe(std::filesystem::path(argv[1]), std::ios::binary);
    image = reinterpret_cast<uintptr_t>(
        VirtualAlloc(nullptr, 0x1390000, MEM_RESERVE | MEM_COMMIT, PAGE_READWRITE));
    if (!image || image == 0x400000) return 2;

    code(exe, 0x96a8a0, 0xa60);
    code(exe, 0x7450b2, 5);
    code(exe, 0x93924c, 6);
    code(exe, 0x93921d, 5);
    constexpr std::array<uint32_t,10> buffers{
        0x939dfd,0x939e27,0x939e51,0x939e7b,0x939ea6,
        0x94bc16,0x94be34,0x94be61,0x94be8e,0x94beb8};
    for (auto site : buffers) code(exe, site, 5);

    set(0x7450b8, uint8_t{0xc3});
    set(0x7450d6, std::array<uint8_t,4>{0x83,0xc4,0x14,0xc3});
    set(0x939290, uint8_t{0xc3});
    set(0x939222, std::array<uint8_t,4>{0x8b,0x45,0xd8,0xc3});
    set(0x402db5, uint8_t{0xe9});
    set(0x402db6, static_cast<uint32_t>(reinterpret_cast<uintptr_t>(&std::sprintf) -
                                      reinterpret_cast<uintptr_t>(at(0x402dba))));

    std::array<uintptr_t, 28> methods{};
    methods[4] = reinterpret_cast<uintptr_t>(&fake_budget);
    methods[8] = reinterpret_cast<uintptr_t>(&fake_display);
    methods[26] = reinterpret_cast<uintptr_t>(&fake_buffer);
    methods[27] = reinterpret_cast<uintptr_t>(&fake_buffer);
    uintptr_t* device = methods.data();
    set(0x10ecb28, &device);
    set(0x10ecb30, uint32_t{3});
    set(0xc06f3c, at(game));
    set(0xc06f40, at(systemOptions));
    set(game + 0x4fa3, uint8_t{1});
    set(0x1710940, &fake_tick);
    set(0x1710898, &fake_module);
    set(0x17109f4, &fake_proc);
    DWORD protection;
    if (!VirtualProtect(at(0x401000), 0x680000, PAGE_EXECUTE_READ, &protection)) return 3;
    FlushInstructionCache(GetCurrentProcess(), nullptr, 0);

    for (unsigned hz : {59u, 120u, 180u, 240u, 360u}) {
        // No menu reload. The cached label follows the live rate.
        gpuHz = hz;
        now += 260;
        for (unsigned id = 0; id < labels.size(); ++id) {
            std::array<char,96> expected{};
            std::snprintf(expected.data(), expected.size(),
                          reinterpret_cast<const char*>(labels[id][0]), hz);
            if (label(id) != expected.data()) {
                std::fprintf(stderr, "Language %u Hz %u had a different label.\n", id, hz);
                return 4;
            }
        }
    }
    if (label(255) != "Monitor at 360 Hz") return 5;

    // The window can move independently of the Direct3D adapter.
    set(0x10bdd20, uint32_t{1});
    if (label(5) != "Monitor a 120 Hz") return 6;
    winHz = 165;
    activeMonitor = 1;
    now += 100;
    if (label(5) != "Monitor a 120 Hz" || nativeQueries != 1) return 7;
    now += 150;
    if (label(5) != "Monitor a 165 Hz" || nativeQueries != 2) return 8;
    if (label(5, 60) != "Monitor a 165 Hz") return 9;

    winQuery = false;
    gpuHz = 0;
    now += 260;
    for (unsigned id = 0; id < labels.size(); ++id)
        if (label(id) != reinterpret_cast<const char*>(labels[id][1])) return 10;
    set(0x10bdd20, uint32_t{0});
    set(0x10bdd30, uint32_t{144});
    if (label(5) != "Monitor a 144 Hz") return 11;

    gpuHz = 180;
    if (run_desktop_profile(at(0x93921d), &device) != 180) return 12;
    gpuHz = 0;
    if (run_desktop_profile(at(0x93921d), &device) != 0) return 13;
    D3DDISPLAYMODE selection{};
    std::array<D3DDISPLAYMODE, 6> modes{{
        {1920,1200,180,D3DFMT_X8R8G8B8}, {1600,900,60,D3DFMT_X8R8G8B8},
        {1600,900,240,D3DFMT_X8R8G8B8}, {1600,900,144,D3DFMT_X8R8G8B8},
        {1600,900,216,D3DFMT_X8R8G8B8}, {1600,900,0,D3DFMT_X8R8G8B8},
    }};
    for (const auto& candidate : modes)
        run_mode(at(0x93924c), &selection, &candidate, 1600, 900, 180);
    if (selection.Width != 1600 || selection.Height != 900 || selection.RefreshRate != 144)
        return 14;
    std::reverse(modes.begin(), modes.end());
    selection = {};
    for (const auto& candidate : modes)
        run_mode(at(0x93924c), &selection, &candidate, 1600, 900, 0);
    if (selection.RefreshRate != 240) return 15;

    for (uint32_t site : buffers) {
        // The native call site supplies ECX with the D3D device's vtable.
        // Enter the wrapper using the same register via a generated thunk.
        const bool isIndex = site == 0x939ea6 || site == 0x94beb8;
        const unsigned format = isIndex ? 0x66 : 0;
        void* result = nullptr;
        constexpr unsigned stock = 400000;
        extern HRESULT call_allocator(void* fn, uintptr_t* table, void* dev, unsigned stock,
                                      unsigned format, void** result, void* shared);
        const auto run = [&](void* shared = nullptr) {
            return call_allocator(call_target(site), device, &device, stock, format, &result, shared);
        };
        attempts.clear();
        videoBudget = 256 * 1024 * 1024;
        limit = 800000;
        if (run() != S_OK || attempts != std::vector<unsigned>{800000}) return 16;
        attempts.clear();
        limit = 400000;
        if (run() != S_OK || attempts != std::vector<unsigned>{800000, 400000}) return 17;
        attempts.clear();
        videoBudget = 64 * 1024 * 1024;
        if (run() != S_OK || attempts != std::vector<unsigned>{400000}) return 18;
        attempts.clear();
        videoBudget = 256 * 1024 * 1024;
        if (run(reinterpret_cast<void*>(6)) != S_OK || attempts != std::vector<unsigned>{400000})
            return 19;
    }

    std::puts("Eight languages, live monitor changes, mode ranking and 40 D3D allocation cases passed.");
}

extern "C" HRESULT run_allocation(void* fn, uintptr_t* table, void* dev, unsigned stock,
                                  unsigned format, void** result, void* shared);
HRESULT call_allocator(void* fn, uintptr_t* table, void* dev, unsigned stock,
                       unsigned format, void** result, void* shared) {
    return run_allocation(fn, table, dev, stock, format, result, shared);
}
asm(R"(
.text
.globl _run_allocation
_run_allocation:
    pushl %ebp
    movl %esp, %ebp
    movl 12(%ebp), %ecx
    pushl 32(%ebp)
    pushl 28(%ebp)
    pushl $0
    pushl 24(%ebp)
    pushl $0x208
    pushl 20(%ebp)
    pushl 16(%ebp)
    call *8(%ebp)
    leave
    ret
)");
