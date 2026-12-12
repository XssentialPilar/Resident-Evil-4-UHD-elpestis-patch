
#include <windows.h>

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <span>
#include <stdexcept>
#include <vector>

extern "C" float run_gravity(void* entry, float speed);
extern "C" float run_blend(void* entry, void* motion);
extern "C" void run_box(void* entry, void* gameState, void* model, float angle);
extern "C" double run_clock(void* entry, double wallTime);
extern "C" unsigned run_pace(void* entry, double wallTime, double configuredStep);
extern "C" float run_timeout(void* entry, void* menu, float remaining);
extern "C" unsigned run_hold(void* entry, uint8_t* counters, unsigned* repeatBits);

asm(R"(
.text
.globl _run_blend
_run_blend:
    pushl %ebp
    movl %esp, %ebp
    subl $0xe4, %esp
    pushl %esi
    pushl %edi
    movl 12(%ebp), %edx
    movl %edx, %edi
    call *8(%ebp)
    flds -0xe4(%ebp)
    popl %edi
    popl %esi
    leave
    ret
.globl _run_gravity
_run_gravity:
    flds 8(%esp)
    call *4(%esp)
    ret
.globl _run_box
_run_box:
    pushl %ebp
    movl %esp, %ebp
    subl $8, %esp
    pushl %ebx
    pushl %esi
    xorl %ebx, %ebx
    movl 12(%ebp), %edx
    movl 16(%ebp), %esi
    movl 20(%ebp), %eax
    movl %eax, -8(%ebp)
    call *8(%ebp)
    popl %esi
    popl %ebx
    leave
    ret
.globl _run_clock
_run_clock:
    fldl 8(%esp)
    call *4(%esp)
    ret
.globl _run_pace
_run_pace:
    pushl %ebp
    movl %esp, %ebp
    subl $0x190, %esp
    movsd 20(%ebp), %xmm0
    movsd %xmm0, -0x18c(%ebp)
    fldl 12(%ebp)
    movl $1, %eax
    call *8(%ebp)
    fstp %st(0)
    leave
    ret
.globl _run_timeout
_run_timeout:
    pushl %esi
    movl 12(%esp), %esi
    flds 16(%esp)
    call *8(%esp)
    flds 0x178(%esi)
    popl %esi
    ret
.globl _run_hold
_run_hold:
    pushl %ebx
    pushl %esi
    pushl %edi
    movl 20(%esp), %edi
    movl 24(%esp), %esi
    movl $4, %ebx
    call *16(%esp)
    movl 12(%esi), %eax
    orl 16(%esi), %eax
    popl %edi
    popl %esi
    popl %ebx
    ret
)");

struct Clock {
    double debt;
    double cadence;
    double inputPhase;
    double wall;
    double simulated;
    double abandoned;
    uint32_t context;
    uint32_t inputTicks;
    float menuStep;
    uint32_t resets;
};
static_assert(sizeof(Clock) == 64);

static uintptr_t base;
static constexpr uint32_t game = 0xd00000;
static constexpr uint32_t menu = 0xd09000;
static constexpr uint32_t state = 0x1785000;

static void* at(uint32_t address) {
    return reinterpret_cast<void*>(base + address - 0x400000);
}

template <class T> static void put(uint32_t address, T data) {
    std::memcpy(at(address), &data, sizeof(data));
}

static void wire(uint32_t address, uintptr_t destination) {
    put(address, uint8_t{0xe9});
    put(address + 1, static_cast<uint32_t>(destination -
        reinterpret_cast<uintptr_t>(at(address + 5))));
}

using Vec3 = std::array<float, 3>;
extern "C" void add_vector(const Vec3* a, const Vec3* b, Vec3* out) {
    const Vec3 result{(*a)[0] + (*b)[0], (*a)[1] + (*b)[1], (*a)[2] + (*b)[2]};
    *out = result;
}

static Clock read_state() {
    Clock clock{};
    std::memcpy(&clock, at(state), sizeof(clock));
    return clock;
}

static void read_code(std::ifstream& file, uint32_t address, size_t length) {
    file.seekg(address - 0x401000 + 0x400);
    if (!file.read(static_cast<char*>(at(address)), length))
        throw std::runtime_error("Could not read native instructions");
}

static void reset(unsigned mode) {
    put(state, Clock{});
    put(0xc2b7a0, mode);
    put(game + 0x20, uint8_t{3});
    put(game + 0x54, uint32_t{0});
    put(game + 0x4fac, uint16_t{0x100});
    put(game + 0x170, uint32_t{0});
    put(game + 0x501c, uint32_t{0});
    put(game + 0x5020, uint32_t{0});
    put(0xc67d44, uint8_t{0});
}

static constexpr auto eps = 2e-9;

static void verify_task_resume() {
    const auto suspend = reinterpret_cast<void (*)(unsigned)>(at(0x6c56f0));
    const auto signal = reinterpret_cast<void (*)(unsigned)>(at(0x6c5730));
    constexpr uint32_t tasks = 0xc67d40;
    for (const auto openingStep : {1.f, .5f, .085f, .019f}) {
        for (const auto closingStep : {1.f, .5f, .060f, .010f}) {
            put(tasks + 4, uint8_t{2});
            put(tasks + 8, 0.f);
            put(tasks + 0xc, .25f);
            put(game + 0x70, openingStep);
            suspend(0);
            put(game + 0x70, closingStep);
            signal(0);
            if (*static_cast<uint8_t*>(at(tasks + 4)) != 2 ||
                *static_cast<float*>(at(tasks + 8)) != 0.f)
                throw std::runtime_error("Menu close left the gameplay task suspended after an FPS change");
            if (*static_cast<float*>(at(tasks + 0xc)) != .25f)
                throw std::runtime_error("Menu close changed the task's sleep timer");
        }
    }

    constexpr uint32_t other = tasks + 0x348;
    put(other + 4, uint8_t{2});
    put(game + 0x70, .9f);
    suspend(1);
    put(game + 0x70, .03f);
    suspend(1);
    put(game + 0x70, 1.f);
    signal(1);
    if (*static_cast<uint8_t*>(at(other + 4)) != 130 ||
        *static_cast<float*>(at(other + 8)) != 1.f ||
        *static_cast<uint8_t*>(at(tasks + 4)) != 2)
        throw std::runtime_error("A task signal released a nested hold or affected another task");
    put(game + 0x70, .004f);
    signal(1);
    signal(1);
    if (*static_cast<uint8_t*>(at(other + 4)) != 2 ||
        *static_cast<float*>(at(other + 8)) != 0.f)
        throw std::runtime_error("Nested task suspension did not balance");
}

static void verify_room_transition() {
    constexpr auto fastFrame = 1.0 / 565;
    constexpr auto tick60 = 1.0 / 60;
    constexpr auto tick30 = 1.0 / 30;
    auto* pacing = at(0x654a5f);
    auto* clock = at(0x746ba7);
    reset(0);
    if (!run_pace(pacing, fastFrame, 0) ||
        std::abs(read_state().simulated - fastFrame) > eps)
        throw std::runtime_error("Unlocked gameplay lost its variable clock");
    struct TransitionState {
        uint8_t routine;
        uint32_t system;
        uint32_t status;
        uint8_t task;
    };
    constexpr std::array states{
        TransitionState{4, 0x1100884, 0x3000110, 2},
        TransitionState{2, 0x1100804, 0x1000010, 2},
        TransitionState{3, 0x1000c04, 0x3081110, 2},
        TransitionState{3, 0x1000804, 0x3080110, 130},
    };
    for (const auto mode : {0u, 30u, 60u}) {
        reset(mode);
        const auto configured = mode == 0 ? 0 : 1.0 / mode;
        const auto expected = mode == 30 ? tick30 : tick60;
        for (const auto& incoming : states) {
            put(game + 0x20, incoming.routine);
            put(game + 0x54, incoming.system);
            put(game + 0x501c, incoming.status);
            put(0xc67d44, incoming.task);
            if (run_pace(pacing, fastFrame, configured) ||
                run_pace(pacing, expected - .0001, configured) ||
                !run_pace(pacing, expected + .001, configured))
                throw std::runtime_error("Room transition accepted the wrong frame cadence");
            const auto accepted = read_state();
            if (std::abs(accepted.simulated - expected) > eps ||
                std::abs(accepted.wall - (expected + .001)) > eps ||
                accepted.debt != 0)
                throw std::runtime_error("Room transition lost its authored timing");
        }
    }
    reset(0);
    put(game + 0x54, uint32_t{0x1000804});
    put(game + 0x501c, uint32_t{0x3000110});
    put(0xc67d44, uint8_t{2});
    if (!run_pace(pacing, fastFrame, 0) ||
        std::abs(run_clock(clock, fastFrame) - fastFrame) > eps)
        throw std::runtime_error("Ordinary gameplay did not resume its configured cadence");
}

struct ScenarioResult {
    double oldSimulated = 0;
    double wall = 0;
    double simulated = 0;
    double maxDebt = 0;
    double largestStep = 0;
};

static ScenarioResult drive(unsigned mode, std::span<const double> steps, bool checkAllTime = true) {
    reset(mode);
    ScenarioResult result{};
    unsigned inputTicks = 0;
    double expectedInputTicks = 0;
    for (const double dt : steps) {
        const auto previous = read_state();
        const auto budget = dt > 0 ? std::min(previous.debt, previous.cadence) : 0.;
        const double applied = run_clock(at(0x746ba7), dt);
        const Clock clock = read_state();
        if (!(applied >= 0 && applied <= 0.100000001) || applied > dt + budget + eps ||
            std::abs(applied - clock.simulated) > eps || clock.inputTicks > 15 ||
            clock.inputPhase < 0 || clock.inputPhase >= 1 || clock.debt > 0.75000001)
            throw std::runtime_error("Out-of-range native simulation or input state");
        result.wall += dt;
        result.oldSimulated += std::min(dt, 0.100);
        result.simulated += applied;
        result.maxDebt = std::max(result.maxDebt, clock.debt);
        result.largestStep = std::max(result.largestStep, applied);
        inputTicks += clock.inputTicks;
        expectedInputTicks += std::min(dt, 0.25) * (mode == 30 ? 30 : 60);
        if (std::abs(result.wall - result.simulated - clock.debt - clock.abandoned) > eps)
            throw std::runtime_error("Simulation clock lost unaccounted time");
    }
    const Clock final = read_state();
    if (checkAllTime &&
        (final.abandoned > eps || final.debt > eps || std::abs(result.wall - result.simulated) > eps))
        throw std::runtime_error("Recoverable stall was not fully repaid");
    if (checkAllTime && std::abs(inputTicks - expectedInputTicks) > 1.000001)
        throw std::runtime_error("Hold clock discarded fractional input");
    return result;
}

// Stop while frame times are still oscillating. A steady tail masks lag by
// giving the clock time to drain a backlog that grew throughout gameplay.
static void verify_live_speed() {
    bool failed = false;
    const auto exercise = [&](const char* name, unsigned mode, std::vector<double> pattern,
                              double peakDebt = 0.) {
        reset(mode);
        auto* pacing = at(0x654a5f);
        const auto threshold = mode ? 1. / mode : 0.;
        for (int i = 0; i < 40; ++i)
            if (!run_pace(pacing, std::max(.004, threshold + .0001), threshold))
                throw std::runtime_error("Warmup frame rejected");
        const double initialDiscard = read_state().abandoned;
        double elapsed = 0, simulated = 0, worst = 0;
        for (int i = 0; i < 200; ++i) {
            for (const auto dt : pattern) {
                if (!run_pace(pacing, dt, threshold))
                    throw std::runtime_error("Eligible frame rejected");
                const auto clock = read_state();
                elapsed += dt;
                simulated += clock.simulated;
                worst = std::max(worst, elapsed - simulated);
                if (clock.simulated > .1 + eps || simulated > elapsed + eps ||
                    std::abs(clock.menuStep - 30 * dt) > 1e-5)
                    throw std::runtime_error("Gameplay step or UI clock out of bounds");
            }
            if (i >= 10 && std::abs(elapsed - simulated) > eps) failed = true;
        }
        std::printf("%s: %.3f / %.3f s (%.2f%%), peak lag %.2f ms\n",
                    name, simulated, elapsed, 100 * simulated / elapsed, worst * 1000);
        if (worst > peakDebt + eps || read_state().abandoned > initialDiscard + eps ||
            std::abs(elapsed - simulated) > eps) failed = true;
    };
    exercise("Fast jitter", 0, {.002, .016, .003, .027});
    exercise("Alternating", 0, {.085, .005});
    exercise("Bursts", 0, {.085, .005, .005, .005});
    exercise("60 limit", 60, {.076, .017, .017});
    exercise("30 limit", 30, {.097, .034, .034});
    exercise("Recurring stalls", 0, {.120, .004, .004, .004}, .020);
    exercise("Heavy alternation", 0, {.150, .005}, .105);
    std::vector<double> jitter;
    uint32_t seed = 0x12ac4;
    for (int i = 0; i < 127; ++i) {
        seed = seed * 1664525u + 1013904223u;
        jitter.push_back(.001 + (seed >> 16) * (.099 / 65535.));
    }
    exercise("Irregular 1-100 ms", 0, jitter);
    if (failed) throw std::runtime_error("Sustained variable frames lost gameplay time");
}

static void verify_concurrent_blends() {
    reset(0);
    // These aligned instances share the same original motion hash. Each
    // must keep its fractional progress even when the byte counter rounds up.
    constexpr uint32_t first = 0xd10000;
    for (unsigned i = 0; i < 8; ++i)
        put((first ^ (i * 0x8040)) + 0xc4, uint16_t{0x0404});
    unsigned frame = 0;
    float elapsed = 0;
    for (float step : {.25f, .5f, .125f, .625f, .5f, 1.5f, .5f}) {
        put(game + 0x530c, ++frame);
        put(game + 0x70, step / 2);
        elapsed += step;
        for (unsigned i = 0; i < 8; ++i) {
            auto* motion = at(first ^ (i * 0x8040));
            const float weight = run_blend(at(0x65f32c), motion);
            if (weight != elapsed / 4 || run_blend(at(0x65f32c), motion) != weight)
                throw std::runtime_error("Concurrent motion blends lost fractional progress");
        }
    }
}

static void verify_menu(unsigned mode, double rate) {
    reset(mode);
    std::array<uint8_t, 64> countdowns{};
    std::array<unsigned, 5> inputFlags{};
    auto* current = countdowns.data() + 32;
    // At this entry the hardware state already says the button is held.
    current[-32] = 24;
    current[0] = 18;
    put(0xc5a670, uint8_t{1});

    unsigned initialRepeat = 0;
    unsigned repeatEvents = 0;
    double elapsed = 0;
    float countdown = 30.0f;
    double expired = 0;
    double firstRepeatAt = 0;
    for (unsigned i = 0; i < static_cast<unsigned>(2 * rate); ++i) {
        // Repeat a short/long pair and include one visible, recoverable stall.
        const double dt = i == 7 ? 0.136 : (i % 2 ? 1.6 : 0.4) / rate;
        run_clock(at(0x746ba7), dt);
        elapsed += dt;
        inputFlags.fill(0);
        run_hold(at(0x96a1b0), current, inputFlags.data());
        if (inputFlags[3]) {
            if (!initialRepeat) firstRepeatAt = elapsed;
            ++initialRepeat;
        }
        if (inputFlags[4]) ++repeatEvents;

        put(menu + 0x178, countdown);
        countdown = run_timeout(at(0x745d39), at(menu), countdown);
        if (countdown < 0) throw std::runtime_error("Menu went below zero");
        if (expired == 0 && countdown == 0) expired = elapsed;
    }
    const double target = 24.0 / (mode == 30 ? 30.0 : 60.0);
    if (!initialRepeat || !repeatEvents || std::abs(expired - 1.0) > 2.0 / rate ||
        firstRepeatAt < target - 1e-6 || firstRepeatAt > target + 3.2 / rate)
        throw std::runtime_error("Inconsistent repeat or menu timeout at the requested refresh rate");
}

static void verify_objects() {
    reset(0);
    int32_t offset{};
    std::memcpy(&offset, at(0x5ce88a), sizeof(offset));
    const auto position = reinterpret_cast<void (*)(const Vec3*, const Vec3*, Vec3*)>(at(0x5ce88e + offset));
    for (const auto& steps : {std::vector<float>{1, 1, 1, 1},
         std::vector<float>{0.74f, 0.26f, 0.12f, 1.74f, 0.81f, 0.33f},
         std::vector<float>(24, 1.0f / 6)}) {
        Vec3 height{0, 300, 0};
        Vec3 velocity{3, 4, -2};
        for (const float dt : steps) {
            put(game + 0x70, dt);
            velocity[1] = run_gravity(at(0x5ce84c), velocity[1]);
            position(&height, &velocity, &height);
        }
        if (std::abs(height[0] - 12) > 0.0001 ||
            std::abs(height[1] - 216) > 0.0001 ||
            std::abs(height[2] + 8) > 0.0001 || std::abs(velocity[1] + 36) > 0.0001)
            { std::fprintf(stderr, "Item: %.6f %.6f %.6f speed %.6f [%zu]\n", height[0], height[1], height[2], velocity[1], steps.size()); throw std::runtime_error("Item fall changed with frame partition"); }
    }

    for (const float dt : {0.1f, 1.0f / 6, 0.5f, 1.0f, 1.9f}) {
        put(game + 0x70, dt);
        put(menu + 0xa4, 0.5f);
        run_box(at(0x6c02e1), at(game), at(menu), 0.3f);
        const float final = *static_cast<float*>(at(menu + 0xa4));
        if (std::abs(final - 0.8f) > 0.00001)
            throw std::runtime_error("Restored chest pose depends on FPS");
    }
}

int wmain(int argc, wchar_t** argv) {
    if (argc != 2) return 1;
    std::ifstream file(std::filesystem::path(argv[1]), std::ios::binary);
    base = reinterpret_cast<uintptr_t>(
        VirtualAlloc(nullptr, 0x1386000, MEM_RESERVE | MEM_COMMIT, PAGE_READWRITE));
    if (!base || base == 0x400000) return 2;
    read_code(file, 0x749600, 0x500);
    read_code(file, 0x746bd0, 0x230);
    read_code(file, 0x65f32c, 5);
    put(0x65f366, uint8_t{0xc3});
    read_code(file, 0x746ba7, 5);
    read_code(file, 0x746b8f, 0x0a);
    read_code(file, 0x654a5f, 5);
    // Stand in for the wait/retry branch. It leaves the FPU sample to the test wrapper.
    put(0x746b99, std::array<uint8_t, 3>{0x31, 0xc0, 0xc3});
    read_code(file, 0x745d39, 9);
    read_code(file, 0x96a1b0, 0x30);
    put(0x654ad5, uint8_t{0xc3});
    put(0x745d42, uint8_t{0xc3});
    put(0x96a1e0, uint8_t{0xc3});
    read_code(file, 0x5ce84c, 6);
    read_code(file, 0x5ce889, 5);
    read_code(file, 0x6c02e1, 0x413);
    read_code(file, 0x6c56f0, 0x83);
    read_code(file, 0x40e1e7, 5);
    read_code(file, 0x428820, 0x57);
    // Apply the relocations for the scheduler routines in this test mapping.
    for (const auto& [operand, target] : std::array{
             std::pair{0x6c56f8u, 0xc06f3cu}, std::pair{0x6c5707u, 0xc67d48u},
             std::pair{0x6c570du, 0xc67d48u}, std::pair{0x6c5713u, 0xc67d44u},
             std::pair{0x6c5741u, 0xc67d48u}, std::pair{0x6c5749u, 0xc67d48u},
             std::pair{0x6c5755u, 0xc06f3cu}, std::pair{0x6c576bu, 0xc67d44u},
             std::pair{0x428828u, 0xc06f3cu}})
        put(operand, reinterpret_cast<uintptr_t>(at(target)));
    put(0x5ce852, uint8_t{0xc3});
    put(0x5ce88e, uint8_t{0xc3});
    put(0x6c06f4, uint8_t{0xc3});
    wire(0x407f63, reinterpret_cast<uintptr_t>(&add_vector));
    put(0xc06f3c, static_cast<uint32_t>(reinterpret_cast<uintptr_t>(at(game))));
    DWORD protection;
    if (!VirtualProtect(at(0x401000), 0x680000, PAGE_EXECUTE_READ, &protection)) return 3;
    FlushInstructionCache(GetCurrentProcess(), nullptr, 0);
    try {
        verify_task_resume();
        verify_room_transition();
        verify_live_speed();
        verify_concurrent_blends();
        unsigned tested = 0;
        for (const unsigned mode : {0u, 30u, 60u}) {
            for (const double rate : {20, 30, 60, 90, 144, 180, 240, 360}) {
                // Start with a stable frame so a new context can initialize.
                std::vector<double> steps(30, 1.0 / rate);
                steps[0] = std::min(steps[0], 1.0/60.0);
                for (size_t i = 0; i < 90; ++i) steps.push_back((i % 2 ? 1.6 : 0.4) / rate);
                steps.insert(steps.end(), {0.147, 1.0 / rate, 0.2944, 0.3678});
                steps.resize(steps.size() + static_cast<size_t>(rate * 8), 1.0 / rate);
                const auto result = drive(mode, steps);
                if (std::abs(result.wall - result.oldSimulated - 0.5092) > eps ||
                    result.maxDebt < 0.4)
                    throw std::runtime_error("Expected irregular-frame simulation loss was not reproduced");
                ++tested;
            }
            for (const double rate : {60, 120, 180, 240, 360}) verify_menu(mode, rate);
        }
        // A two-second suspension isn't treated as interactive time.
        reset(0);
        run_clock(at(0x746ba7), 1.0/180);
        run_clock(at(0x746ba7), 0.19);
        const auto pending = read_state().debt;
        if (run_clock(at(0x746ba7), 0) != 0 || read_state().debt != pending)
            throw std::runtime_error("Zero elapsed time drained pending simulation");
        run_clock(at(0x746ba7), 2);
        auto suspended = read_state();
        if (suspended.debt > eps || suspended.abandoned < 2 || suspended.resets != 2)
            throw std::runtime_error("Suspension retained pending time");

        run_clock(at(0x746ba7), 0.19);
        put(game + 0x501c, uint32_t{0x40000});
        run_clock(at(0x746ba7), 1.0/180);
        if (read_state().debt > eps || read_state().resets != 3)
            throw std::runtime_error("Inventory inherited gameplay time");

        run_clock(at(0x746ba7), .230);
        put(game + 0x501c, uint32_t{0});
        if (std::abs(run_clock(at(0x746ba7), .004) - .004) > eps || read_state().debt > eps)
            throw std::runtime_error("Gameplay inherited inventory time");
        run_clock(at(0x746ba7), .175);
        put(game + 0x4fac, uint16_t{0x101});
        if (std::abs(run_clock(at(0x746ba7), .006) - .006) > eps || read_state().debt > eps)
            throw std::runtime_error("New room inherited pending time");

        verify_objects();
        std::printf("Concurrent blends, task resume, room transition timing, %u recovery profiles, 15 input/countdown combinations, "
                    "suspension, inventory, treasure fall and chest pose passed.\n", tested);
    } catch (const std::exception& error) {
        std::fprintf(stderr, "%s\n", error.what());
        return 4;
    }
}
