#include <windows.h>

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <stdexcept>
#include <vector>
#include "aspect-model.h"

static void check(bool ok, const char* message) {
    if (!ok) throw std::runtime_error(message);
}

static void close_to(double actual, double expected, double tolerance, const char* message) {
    if (!(std::abs(actual - expected) <= tolerance)) {
        std::fprintf(stderr, "%s: got %.9f, expected %.9f\n", message, actual, expected);
        throw std::runtime_error(message);
    }
}

class Image {
    static constexpr uint32_t preferred = 0x400000;
    uint8_t* memory = nullptr;

public:
    explicit Image(const wchar_t* path) {
        std::ifstream stream(std::filesystem::path(path), std::ios::binary | std::ios::ate);
        check(bool(stream) && stream.tellg() > 4096, "Open the patched PE");
        std::vector<uint8_t> bytes(static_cast<size_t>(stream.tellg()));
        stream.seekg(0);
        check(bool(stream.read(reinterpret_cast<char*>(bytes.data()), bytes.size())), "Read the PE");
        const auto* dos = reinterpret_cast<const IMAGE_DOS_HEADER*>(bytes.data());
        check(dos->e_magic == IMAGE_DOS_SIGNATURE && dos->e_lfanew > 0 &&
              size_t(dos->e_lfanew) + sizeof(IMAGE_NT_HEADERS32) <= bytes.size(), "Read DOS header");
        const auto* nt = reinterpret_cast<const IMAGE_NT_HEADERS32*>(bytes.data() + dos->e_lfanew);
        const auto imageSize = nt->OptionalHeader.SizeOfImage;
        check(nt->Signature == IMAGE_NT_SIGNATURE && nt->OptionalHeader.ImageBase == preferred &&
              (imageSize == 0x1387000 || imageSize == 0x1388000), "Read the audited image layout");
        memory = static_cast<uint8_t*>(VirtualAlloc(nullptr, imageSize, MEM_RESERVE | MEM_COMMIT,
                                                      PAGE_EXECUTE_READWRITE));
        check(memory && reinterpret_cast<uintptr_t>(memory) != preferred, "Relocate the PE");
        for (unsigned i = 0; i < nt->FileHeader.NumberOfSections; ++i) {
            const auto& section = IMAGE_FIRST_SECTION(nt)[i];
            if (!section.SizeOfRawData) continue;
            check(uint64_t(section.PointerToRawData) + section.SizeOfRawData <= bytes.size() &&
                  uint64_t(section.VirtualAddress) + section.SizeOfRawData <= imageSize, "Read PE sections");
            std::memcpy(memory + section.VirtualAddress, bytes.data() + section.PointerToRawData,
                        section.SizeOfRawData);
        }
        const auto& reloc = nt->OptionalHeader.DataDirectory[IMAGE_DIRECTORY_ENTRY_BASERELOC];
        check(uint64_t(reloc.VirtualAddress) + reloc.Size <= imageSize, "Read relocation directory");
        for (unsigned offset = 0; offset < reloc.Size;) {
            const auto* block = reinterpret_cast<const IMAGE_BASE_RELOCATION*>(memory + reloc.VirtualAddress + offset);
            check(block->SizeOfBlock >= sizeof(*block) && offset + block->SizeOfBlock <= reloc.Size,
                  "Read relocation block");
            const auto* slots = reinterpret_cast<const uint16_t*>(block + 1);
            const auto count = (block->SizeOfBlock - sizeof(*block)) / sizeof(*slots);
            for (unsigned j = 0; j < count; ++j) {
                if (!(slots[j] >> 12)) continue;
                const auto rva = block->VirtualAddress + (slots[j] & 0xfff);
                check(slots[j] >> 12 == IMAGE_REL_BASED_HIGHLOW && rva <= imageSize - 4, "Relocate operand");
                auto address = read<uint32_t>(preferred + rva);
                write(preferred + rva, address + reinterpret_cast<uintptr_t>(memory) - preferred);
            }
            offset += block->SizeOfBlock;
        }
        FlushInstructionCache(GetCurrentProcess(), memory, imageSize);
    }

    ~Image() { if (memory) VirtualFree(memory, 0, MEM_RELEASE); }
    template<class T> T at(unsigned va) const { return reinterpret_cast<T>(memory + va - preferred); }
    template<class T> T read(unsigned va) const {
        T value;
        std::memcpy(&value, at<const void*>(va), sizeof(value));
        return value;
    }
    template<class T> void write(unsigned va, T value) const {
        std::memcpy(at<void*>(va), &value, sizeof(value));
    }
    template<class T> T call_target(unsigned va) const {
        check(read<uint8_t>(va) == 0xe8, "Expected a patched CALL");
        return at<T>(va + 5 + read<int32_t>(va + 1));
    }
};

using Matrix = std::array<float, 16>;
using Ortho = void (__cdecl*)(float*, float, float, float, float, float, float);
using Perspective = void (__cdecl*)(float*, float, float, float, float);
using LightPerspective = void (__cdecl*)(float*, float, float, float, float, float, float, float, float);
using Frustum = void (__thiscall*)(void*, float, float, float, float);
using SpriteDraw = void (__thiscall*)(void*, const uint8_t*);

static std::vector<UiSprite> drawnBackdrops;

static void record_backdrop(const UiSprite* sprite) {
    drawnBackdrops.push_back(*sprite);
}

// Exercise the native square-target call site with valid arguments in the
// private PE mapping. Its real caller relies on a loaded render subsystem.
static Perspective square_projection(const Image& image) {
    constexpr unsigned thunk = 0x6ca4c0;
    constexpr unsigned call = 0x6ca4d9;
    static constexpr uint8_t pushArg[] = {0xff, 0x74, 0x24, 0x14};
    const auto code = image.at<uint8_t*>(thunk);
    for (unsigned argument = 0; argument < 5; ++argument)
        std::memcpy(code + argument * sizeof(pushArg), pushArg, sizeof(pushArg));
    code[20] = 0xe9;
    image.write<int32_t>(thunk + 21, call - (thunk + 25));
    image.write<uint32_t>(call + 5, 0xc314c483); // add esp, 20; ret
    FlushInstructionCache(GetCurrentProcess(), code, 32);
    return image.at<Perspective>(thunk);
}

int wmain(int argc, wchar_t** argv) try {
    check(argc == 2, "Usage: comprobar-aspecto.exe patched-executable");
    const Image image(argv[1]);
    const auto setup = image.at<void (__cdecl*)(int, int, int, int, int)>(0x93a320);
    const auto viewport = image.at<void (__cdecl*)(unsigned, unsigned)>(0x976960);
    const auto originalOrtho = image.at<Ortho>(0x40c2b1);
    const auto text = image.call_target<Ortho>(0x7179e2);
    const auto cursor = image.call_target<Ortho>(0x6a6192);
    const auto hitTest = image.call_target<Ortho>(0x717f49);
    const auto menu = image.call_target<Ortho>(0x9e4cc7);
    const auto imageFit = image.call_target<Ortho>(0x657099);
    const auto movie = image.call_target<Ortho>(0x6cce03);
    const auto camera = image.call_target<float (__cdecl*)()>(0x6f0053);
    const auto perspective = image.at<Perspective>(0x40ec3c);
    const auto squarePerspective = square_projection(image);
    const auto lightPerspective = image.at<LightPerspective>(0x403e72);
    const auto frustum = image.at<Frustum>(0x402c5c);
    const auto sprite = image.call_target<SpriteDraw>(0x64a288);
    const auto readState = [&] { return image.read<AspectState>(0x1786600); };
    close_to(camera(), 4.0 / 3.0, 1e-6, "Perspective is initialized safely before the first backbuffer");
    Matrix initial{}, stock{};
    text(initial.data(), 384.f, 0.f, 0.f, 512.f, 0.f, 1.f);
    originalOrtho(stock.data(), 384.f, 0.f, 0.f, 512.f, 0.f, 1.f);
    check(initial == stock, "Projection remains stock before a valid resolution");
    constexpr float baseAspect = 4.f / 3.f;
    Matrix stockCamera{}, stockLight{}, stockSquare{};
    perspective(stockCamera.data(), 45.f, baseAspect, 1.f, 1000.f);
    lightPerspective(stockLight.data(), 45.f, baseAspect, 1.f, 1.f, 0.5f, 0.5f, 0.f, 0.f);
    perspective(stockSquare.data(), 45.f, 1.f, 1.f, 1000.f);
    std::array<float, 256> stockFrustum{};
    frustum(stockFrustum.data(), 45.f, baseAspect, 1.f, 1000.f);
    std::array<uint8_t, 0x5024> global{};
    std::array<uint8_t, 0x144> unit{};
    image.write(0xc06f3c, global.data());
    // No renderer is needed in the verifier. Mark calls to the real draw path.
    constexpr unsigned drawCounter = 0x1786680;
    uint8_t markDraw[] = {0xff, 0x05, 0, 0, 0, 0, 0xc2, 4, 0}; // inc [counter]; ret 4
    const auto counter = image.at<uint32_t*>(drawCounter);
    std::memcpy(markDraw + 2, &counter, sizeof(counter));
    const auto draw = image.at<uint8_t*>(0x405579);
    std::memcpy(draw, markDraw, sizeof(markDraw));
    FlushInstructionCache(GetCurrentProcess(), draw, sizeof(markDraw));
    const auto backdrop = image.at<DrawUiSprite>(0x40810c);
    const auto drawQuad = image.at<uint8_t*>(0x644f10);
    drawQuad[0] = 0xb8;
    image.write<uintptr_t>(0x644f11, reinterpret_cast<uintptr_t>(&record_backdrop));
    drawQuad[5] = 0xff;
    drawQuad[6] = 0xe0;
    FlushInstructionCache(GetCurrentProcess(), drawQuad, 7);
    const auto measureLabel = [&](unsigned address, const uint8_t* label) {
        const auto target = image.call_target<void*>(address);
        auto* bridge = image.at<uint8_t*>(0x6a4cf0);
        uint8_t code[] = {0x56, 0x8b, 0x74, 0x24, 8, 0xe8, 0, 0, 0, 0, 0x5e, 0xc3};
        const auto displacement = reinterpret_cast<intptr_t>(target) - reinterpret_cast<intptr_t>(bridge + 10);
        std::memcpy(code + 6, &displacement, 4);
        std::memcpy(bridge, code, sizeof(code));
        FlushInstructionCache(GetCurrentProcess(), bridge, sizeof(code));
        return reinterpret_cast<float (__cdecl*)(const uint8_t*)>(bridge)(label);
    };
    unit[2] = 0x30;
    sprite(nullptr, unit.data());
    check(*counter == 1 && readState().apertureSkips == 0, "Startup draws original overlays");
    image.write(0xc2cf88, 1u);
    const std::array<std::array<int, 2>, 11> modes{{
        {1920, 1080}, {1920, 1200}, {1024, 768}, {1280, 1024}, {1280, 768}, {1600, 1024},
        {2560, 1080}, {5120, 1440}, {720, 1280}, {1173, 851}, {1920, 1080},
    }};
    unsigned frame = 0;
    for (const auto& mode : modes) {
        const auto [width, height] = mode;
        setup(width, height, 60, 0, 0);
        const auto state = readState();
        const double aspect = double(width) / height;
        const double relative = aspect / (16.0 / 9.0);
        check(state.width == unsigned(width) && state.height == unsigned(height) && state.changes == ++frame,
              "Backbuffer size and reset must be reflected immediately");
        check(image.read<int>(0x10ed72c) == width && image.read<int>(0x10ed728) == height,
              "Keep both stock D3D dimensions");
        close_to(state.aspect, aspect, 1e-6, "Physical aspect");
        close_to(camera(), 0.75 * aspect, 1e-6, "Native perspective coefficient");
        close_to(state.worldWidth, 720 * aspect, 1e-9, "World viewport width");
        close_to(state.uiWidth, std::max(1280.0, 720 * aspect), 1e-9, "UI width preserves safe area");
        close_to(state.effect, -2.0 / (3.0 * aspect), 1e-9, "Effect projection coefficient");
        close_to(state.focalScale, std::min(1.0, relative), 1e-6, "Preserve native camera framing");
        image.write(0xc2cf84, 0.0f);
        viewport(640, 448);
        close_to(image.read<float>(0x10bdd3c) * 448, height, 0.002, "Full-height gameplay viewport");
        image.write(0xc2cf84, 20.0f);
        viewport(640, 448);
        close_to(image.read<float>(0x10bdd3c) * (448 - 40), height, 0.002,
                 "Authored cinematic aperture remains in the viewport math");

        Matrix view{}, projectedSprite{}, square{};
        perspective(view.data(), 45.f, camera(), 1.f, 1000.f);
        lightPerspective(projectedSprite.data(), 45.f, camera(), 1.f, 1.f, 0.5f, 0.5f, 0.f, 0.f);
        squarePerspective(square.data(), 45.f, 1.f, 1.f, 1000.f);
        check(square == stockSquare, "A fixed-aspect render target is unchanged");
        for (const auto& pair : {std::pair{&view, &stockCamera}, std::pair{&projectedSprite, &stockLight}}) {
            const double fractionX = (*pair.first)[0] / (*pair.second)[0];
            const double fractionY = (*pair.first)[5] / (*pair.second)[5];
            close_to(fractionX, std::min(1.0, 1 / relative), 1e-6, "Native world/HUD projection keeps both side edges");
            close_to(fractionY, std::min(1.0, relative), 1e-6, "Native world/HUD projection keeps top and bottom edges");
            close_to((fractionX * width) / (fractionY * height), 16.0 / 9.0, 1e-5,
                     "World and projected HUD maintain original object proportions");
        }
        std::array<float, 256> visibility{};
        frustum(visibility.data(), 45.f, camera(), 1.f, 1000.f);
        constexpr unsigned cornerX = (0x1c4 + 0x48) / sizeof(float);
        constexpr unsigned cornerY = cornerX + 1;
        close_to(visibility[cornerX] / stockFrustum[cornerX], std::max(1.0, relative), 1e-6,
                 "Frustum sees the full horizontal field");
        close_to(visibility[cornerY] / stockFrustum[cornerY], std::max(1.0, 1 / relative), 1e-6,
                 "Frustum sees the full vertical field");
        const auto testSprite = [&](uint8_t type, uint32_t flags, bool drawExpected, bool scripted = false) {
            const unsigned calls = *counter;
            const AspectState before = readState();
            unit[2] = type;
            std::memcpy(global.data() + 0x501c, &flags, sizeof(flags));
            sprite(nullptr, unit.data());
            const AspectState after = readState();
            check(*counter == calls + drawExpected &&
                  after.apertureSkips == before.apertureSkips + (!drawExpected && !scripted) &&
                  after.sceneApertureSkips == before.sceneApertureSkips + (!drawExpected && scripted),
                  "Omit the aperture only in the rendered scene");
        };
        testSprite(0x30, 0x03200110, false);
        testSprite(0x21, 0x03200110, true);
        for (uint32_t authored : {0x08000000u, 0x00100000u, 0x1000u}) {
            testSprite(0x30, 0x03000110u | authored, false, true);
            testSprite(0x24, 0x03000110u | authored, true);
            testSprite(0x25, 0x03000110u | authored, true);
            testSprite(0x2c, 0x03000110u | authored, true);
        }
        for (uint32_t moviePlaying : {0x10000000u, 0x04000000u})
            testSprite(0x30, 0x03001110u | moviePlaying, true);

        UiSprite art{};
        art.transform[0] = art.transform[5] = art.transform[10] = 1.f;
        art.corners[0] = {-320.f, 180.f, 0.f};
        art.corners[1] = {320.f, 180.f, 0.f};
        art.corners[2] = {320.f, -180.f, 0.f};
        art.corners[3] = {-320.f, -180.f, 0.f};
        art.u1 = art.v1 = 1.f;
        const auto testBackdrop = [&](unsigned char group, float halfHeight) {
            art.group = group;
            art.unitNumber = 6;
            art.corners[0].y = art.corners[1].y = halfHeight;
            art.corners[2].y = art.corners[3].y = -halfHeight;
            const UiSprite before = art;
            const auto countX = static_cast<size_t>(std::ceil((320.0 * state.fitX - 320.0) / 640.0));
            const auto countY = static_cast<size_t>(std::ceil(
                std::max(0.0, 180.0 * state.fitY - halfHeight) / (2.0 * halfHeight)));
            drawnBackdrops.clear();
            backdrop(&art);
            check(drawnBackdrops.size() == 1 + 2 * (countX + countY),
                  "Draw only the artwork and exposed background edges");
            check(std::memcmp(&drawnBackdrops.front(), &before, sizeof(art)) == 0 &&
                  std::memcmp(&art, &before, sizeof(art)) == 0, "Do not reshape or mutate the original panel");
            if (countX) {
                const auto& left = drawnBackdrops[1];
                const auto& right = drawnBackdrops[2];
                close_to(left.corners[0].x, -320.0 * state.fitX, 1e-4, "Left background reaches display edge");
                close_to(right.corners[1].x, 320.0 * state.fitX, 1e-4, "Right background reaches display edge");
                check(left.corners[1].x == -320.f && left.u1 == art.u0 &&
                      right.corners[0].x == 320.f && right.u0 == art.u1,
                      "Side reflections meet the original edge UV");
                close_to(left.u0 - left.u1, (left.corners[1].x - left.corners[0].x) / 640.0,
                         1e-6, "Left texture retains the original scale");
                close_to(right.u0 - right.u1, (right.corners[1].x - right.corners[0].x) / 640.0,
                         1e-6, "Right texture retains the original scale");
            }
            if (countY) {
                const auto& bottom = drawnBackdrops[1];
                const auto& top = drawnBackdrops[1 + countY];
                close_to(drawnBackdrops.back().corners[0].y, 180.0 * state.fitY, 1e-4,
                         "Top background reaches display edge");
                close_to(drawnBackdrops[countY].corners[2].y, -180.0 * state.fitY, 1e-4,
                         "Bottom background reaches display edge");
                check(top.corners[2].y == halfHeight && top.v1 == art.v0 &&
                      bottom.corners[0].y == -halfHeight && bottom.v0 == art.v1,
                      "Vertical reflections meet the original edge UV");
                close_to(top.v0 - top.v1, (top.corners[0].y - top.corners[2].y) / (2 * halfHeight),
                         1e-6, "Top texture retains the original scale");
                close_to(bottom.v0 - bottom.v1, (bottom.corners[0].y - bottom.corners[2].y) / (2 * halfHeight),
                         1e-6, "Bottom texture retains the original scale");
                for (size_t i = 1; i < countY; ++i) {
                    const auto& lower = drawnBackdrops[i + 1];
                    const auto& upper = drawnBackdrops[countY + i + 1];
                    check(lower.corners[0].y == drawnBackdrops[i].corners[2].y &&
                          lower.v0 == drawnBackdrops[i].v1 &&
                          upper.corners[2].y == drawnBackdrops[countY + i].corners[0].y &&
                          upper.v1 == drawnBackdrops[countY + i].v0,
                          "Additional vertical panels preserve position and texture continuity");
                }
            }
        };
        testBackdrop(0x2b, 194.f);
        testBackdrop(0x14, 180.f);
        testBackdrop(0x18, 180.f);
        testBackdrop(0x26, 180.f);
        testBackdrop(0x28, 180.f);
        const auto testAnchor = [&](uint8_t group, uint32_t flags, double right, double bottom) {
            art.group = group;
            const UiSprite before = art;
            std::memcpy(global.data() + 0x501c, &flags, sizeof(flags));
            drawnBackdrops.clear();
            backdrop(&art);
            check(drawnBackdrops.size() == 1, "HUD and prompt are drawn exactly once");
            UiSprite anchored = drawnBackdrops.front();
            close_to(anchored.transform[3], right, 1e-4, "Keep the HUD near the right edge");
            close_to(anchored.transform[7], -bottom, 1e-4, "Keep the HUD and prompt near the lower edge");
            anchored.transform[3] = anchored.transform[7] = 0.f;
            check(std::memcmp(&anchored, &before, sizeof(art)) == 0 &&
                  std::memcmp(&art, &before, sizeof(art)) == 0, "Only the rendered position changes");
        };
        const double right = 320 * std::max(0.0, relative - 1);
        const double bottom = 180 * std::max(0.0, 1 / relative - 1);
        for (uint8_t group : {0x21, 0x32, 0x34}) testAnchor(group, 0x03200110, right, bottom);
        testAnchor(0x20, 0x03200110, 0, bottom);
        testAnchor(0x23, 0x03200110, 0, 0);
        testAnchor(0x21, 0x01040010, 0, 0);
        testAnchor(0x21, 0x03100110, 0, 0);
        std::array<uint8_t, 0x144> label{};
        const float labelY = -140.f;
        std::memcpy(label.data() + 0x98, &labelY, sizeof(labelY));
        for (unsigned route : {0x58a167u, 0x58a1d8u}) {
            constexpr uint32_t play = 0x03200110;
            constexpr uint32_t cinematic = 0x03100110;
            std::memcpy(global.data() + 0x501c, &play, sizeof(play));
            close_to(measureLabel(route, label.data()), labelY - bottom, 1e-4,
                     "Action label follows the same lower anchor as the button");
            std::memcpy(global.data() + 0x501c, &cinematic, sizeof(cinematic));
            close_to(measureLabel(route, label.data()), labelY, 1e-4,
                     "Scripted action labels keep their authored position");
        }

        Matrix glyph{}, mouse{}, hit{}, title{}, page{}, film{};
        text(glyph.data(), 384.f, 0.f, 0.f, 512.f, 0.f, 1.f);
        cursor(mouse.data(), 384.f, 0.f, 0.f, 512.f, 0.f, 1.f);
        hitTest(hit.data(), 384.f, 0.f, 0.f, 512.f, 0.f, 1.f);
        menu(title.data(), 360.f, -360.f, -640.f, 640.f, 0.f, 1.f);
        imageFit(page.data(), 448.f, 0.f, 0.f, 640.f, 0.f, 1.f);
        movie(film.data(), 218.4f, -218.4f, -256.f, 256.f, 0.f, 1.f);
        check(glyph == mouse && mouse == hit, "Text, pointer, and hit testing use identical logical bounds");
        const auto verify = [&](const Matrix& m, double w, double h) {
            const double fractionX = std::abs(m[0]) * w / 2;
            const double fractionY = std::abs(m[5]) * h / 2;
            close_to(fractionX, std::min(1.0, 1 / relative), 1e-6, "Content fits horizontally");
            close_to(fractionY, std::min(1.0, relative), 1e-6, "Content fits vertically");
            close_to((width * fractionX) / (height * fractionY), 16.0 / 9.0, 1e-5,
                     "Projection retains the authored pixel proportions");
        };
        verify(glyph, 512, 384);
        verify(title, 1280, 720);
        verify(page, 640, 448);
        verify(film, 512, 436.8);
        close_to(double(glyph[0]) * 256 + glyph[3], 0, 1e-6, "Text stays horizontally centered");
        close_to(double(glyph[5]) * 192 + glyph[7], 0, 1e-6, "Text stays vertically centered");
        setup(width, height, 60, 0, 0);
        check(readState().changes == frame, "Identical mode does not recalculate");
        std::printf("PASS %dx%d   display %.5f  world %.2f  UI fit %.3f x %.3f\n",
                    width, height, state.aspect, state.worldWidth, state.fitX, state.fitY);
    }
    setup(1920, 0, 60, 0, 0);
    check(readState().width == 1920 && readState().height == 1080 && readState().changes == frame,
          "Zero height during reset retains last valid projection");
    check(readState().perspectiveCalls == frame * 2 && readState().frustumCalls == frame,
          "Camera and visibility hooks ran for every tested mode");
    std::puts("PASS native D3D viewport, camera, visibility, HUD, media and input geometry");
    return 0;
} catch (const std::exception& error) {
    std::fprintf(stderr, "FAIL: %s\n", error.what());
    return 1;
}
