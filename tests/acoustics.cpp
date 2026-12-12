#include "acoustics-model.h"
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <initializer_list>

struct House {
    bool aperture, partition;
    float depth;
    float apertureWidth = 1050, apertureBottom = 850, apertureTop = 2350;
    bool exteriorBarrier = false;
    bool taperedOpening = false;
};
static unsigned now;
static unsigned __stdcall tick() { return now; }

static void* __thiscall ray(void* scene, const Point3* a, const Point3* b, unsigned selector, unsigned) {
    auto& house = *static_cast<House*>(scene);
    const auto crossing = [](float first, float second, float plane, float& fraction) {
        if ((first < plane) == (second < plane)) return false;
        fraction = (plane - first) / (second - first);
        return fraction > 0.0001f && fraction < 0.9999f;
    };
    float f;
    for (float x : {0.f, -house.depth}) {
        if (!crossing(a->x, b->x, x, f)) continue;
        const float y = a->y + f * (b->y - a->y);
        const float z = a->z + f * (b->z - a->z);
        if (y < 0 || y > 3000 || std::abs(z) > house.depth) continue;
        const float width = house.taperedOpening && y > 1800 ? house.apertureWidth / 2 : house.apertureWidth;
        if (x == 0 && house.aperture && std::abs(z - 1625) < width / 2 &&
            y > house.apertureBottom && y < house.apertureTop) continue;
        return scene;
    }
    for (float z : {-house.depth, house.depth}) {
        if (crossing(a->z, b->z, z, f)) {
            const float x = a->x + f * (b->x - a->x);
            if (x < 0 && x > -house.depth) return scene;
        }
    }
    if (house.exteriorBarrier && crossing(a->x, b->x, 14000, f)) {
        const float height = a->y + f * (b->y - a->y);
        if (height >= 0 && height < 2000) return scene;
    }
    if (house.partition && crossing(a->x, b->x, -1250, f)) return scene;
    if (selector == 0) {
        for (float y : {0.f, 3000.f}) {
            if (!crossing(a->y, b->y, y, f)) continue;
            const float x = a->x + f * (b->x - a->x);
            if (y == 0 || (x < 0 && x > -house.depth)) return scene;
        }
    }
    return nullptr;
}

static void check(bool ok, const char* explanation) {
    if (!ok) {
        std::fprintf(stderr, "FAIL: %s\n", explanation);
        std::exit(1);
    }
}

struct TestCue {
    void** methods;
    unsigned flags = 4;
    unsigned playCalls = 0, matrixCalls = 0, destroyCalls = 0;
    bool fails = false;
    float matrix[4]{};
};

static long __stdcall playCue(TestCue* cue) {
    ++cue->playCalls;
    if (cue->fails) return -1;
    cue->flags = 8;
    return 0;
}

static long __stdcall stateCue(TestCue* cue, unsigned* flags) {
    *flags = cue->flags;
    return 0;
}

static long __stdcall destroyCue(TestCue* cue) {
    ++cue->destroyCalls;
    return 0;
}

static long __stdcall matrixCue(TestCue* cue, unsigned inputs, unsigned outputs, const float* matrix) {
    check(inputs == 2 && (outputs == 2 || outputs == 6), "The atmosphere keeps its native stereo source");
    ++cue->matrixCalls;
    if (cue->fails) return -1;
    std::memcpy(cue->matrix, matrix, sizeof(cue->matrix));
    return 0;
}

static void checkCueLifecycle() {
    void* methods[]{reinterpret_cast<void*>(playCue), nullptr, reinterpret_cast<void*>(stateCue),
                    reinterpret_cast<void*>(destroyCue), reinterpret_cast<void*>(matrixCue)};
    TestCue object{methods};
    AcousticState state{};
    NativeCue cues[96]{};
    cues[0] = {0, 0, 0, &object, 1, 2, 0, 3};
    check(re4play(state, cues[0]) == 0 && re4play(state, cues[0]) == 0 && object.playCalls == 1,
          "Repeated play of the same prepared cue cannot restart it");
    unsigned char request[44]{}, sounds[64 * 0x8c]{}, midi[8 * 0x94]{};
    const auto write = [](unsigned char* data, unsigned offset, auto value) {
        std::memcpy(data + offset, &value, sizeof(value));
    };
    write(request, 8, static_cast<unsigned short>(6));
    write(request, 10, static_cast<unsigned short>(86));
    write(request, 12, 17u);
    write(sounds, 4, 6u);
    write(sounds, 8, 86u);
    write(sounds, 0x24, static_cast<unsigned short>(1));
    write(sounds, 0x28, 17u);
    check(re4dup(state, request, sounds, cues) == 1, "The same active request is rejected");
    write(request, 12, 18u);
    check(re4dup(state, request, sounds, cues) == 0, "A different emitter's cue still plays");
    write(midi, 8, static_cast<unsigned short>(3));
    write(midi, 0x14, static_cast<unsigned short>(2));
    write(midi, 0x4c, static_cast<unsigned short>(0x10));
    state.ambientCommand = 0xfffe4000;
    re4atm(state, midi, cues, 3);
    re4atm(state, midi, cues, 3);
    check(object.matrixCalls == 1 && object.matrix[0] < .001f && object.matrix[1] > .24f,
          "The ambience uses one rightward matrix for a new aperture estimate");
    re4atm(state, midi, cues, 0x3f);
    check(object.matrixCalls == 2, "A speaker layout change invalidates an unchanged matrix");
    state.ambientCommand = 0x7fff6666;
    object.fails = true;
    re4atm(state, midi, cues, 3);
    object.fails = false;
    re4atm(state, midi, cues, 3);
    check(object.matrixCalls == 4 && state.ambientErrors == 1 && object.matrix[1] == 0 &&
          std::abs(object.matrix[3] - .4f) < .001f, "Retry a rejected matrix on the next audio update");
    object.flags = 4;
    object.fails = true;
    check(re4play(state, cues[0]) == -1 && cues[0].object == nullptr && object.destroyCalls == 1,
          "A failed playback does not leave a prepared voice registered");
}

static long __stdcall setWet(void*, float, unsigned) { return 0; }

static void checkAmbience(const AcousticTuning& tuning) {
    void* methods[13]{};
    methods[12] = reinterpret_cast<void*>(setWet);
    TestCue voice{methods};
    AcousticState state{};
    float view[9]{};
    view[8] = 1.f;
    const AcousticWorld world{ray, nullptr, tick, nullptr, &state, 0, view};
    float wet = 0;
    const auto advance = [&](unsigned ms) {
        now += ms;
        re4verb(&voice, world, tuning, {}, &wet);
        return (state.ambientCommand & 65535) / 65535.f;
    };
    state.space.initialized = 1;
    state.ambientGain = 1;
    state.ambientDirection = {1, 0, 0};
    now = 0xffffff80u;
    check(advance(50) == 1, "An outdoor cue starts at its authored level");
    state.ambientGain = 0;
    const float first = advance(50);
    check(first > .94f && first < 1 && advance(0) == first, "A missed opening cannot abruptly mute ambience");
    float level = first;
    for (int i = 0; i < 80; ++i) {
        const float next = advance(50);
        check(next <= level && next >= .399f, "Stable decay through clock wraparound");
        level = next;
    }
    check(level < .405f && std::abs(state.appliedBearing) < .01f, "Room tone settles at center");
    state.ambientGain = .45f;
    for (int i = 0; i < 30; ++i) level = advance(50);
    check(level > .55f && level < .65f && state.appliedBearing > .2f, "An opening adds directional energy");
    state.ambientGain = 1;
    check(advance(2500) < .75f, "A long menu pause cannot skip the fade");
    for (int i = 0; i < 30; ++i) level = advance(50);
    check(level > .99f && state.appliedBearing <= .75f, "Full recovery with stereo width");
}

int main() {
    checkCueLifecycle();
    AcousticState state{};
    Point3 listener{-2350, 0, 0};
    House house{true, false, 4500};
    const AcousticWorld world{ray, &house, tick, &listener, &state, 0x101};
    constexpr AcousticTuning t{
        1, .5, .001, 1500, 96, 8500, 20000, 4500,
        {380, 850, 1550, 2900, 4600}, 620,
        .18, .38, .48, 1700, .587, 2.8, .18, .18, 343,
        .30, .81, 2, 85, 100, .4, 3.281
    };
    checkAmbience(t);
    re4room(&listener, world, t);
    check(state.roomProfile == 3 && state.space.wet == t.closedWet, "Roof and room boundaries");
    check(state.solidAngle > 0 && state.ambientGain > 0 && state.ambientGain < 1 &&
          state.ambientDirection.x > .4f && state.roomVolume > 10,
          "Exterior atmosphere enters from the opening and the enclosure has measured volume");
    const float smallDecay = state.space.decay;
    const Point3 outside{2350, 1500, 0};
    AcousticPath path{};
    re4path(&outside, world, t, path);
    check(path.kind == 2 && path.arrival.z > 1100 && path.arrival.z < 2150 && path.gain > .20f,
          "Exterior path bends through the window's clear opening");
    const unsigned openingRays = state.rays;
    re4path(&outside, world, t, path);
    check(state.rays == openingRays, "Gain and panning share the same collision sample");
    const float windowGain = path.gain;
    const float windowArea = path.apertureArea;
    check(windowArea > 0, "The open path has a measured cross section");
    house.taperedOpening = true;
    now += 34;
    re4path(&outside, world, t, path);
    check(path.kind == 2 && path.apertureArea < windowArea,
          "Geometry above the direct ray reduces the area of a tapered opening");
    house.taperedOpening = false;
    house.apertureWidth = 240;
    house.apertureBottom = 1300;
    house.apertureTop = 1800;
    now += 34;
    re4path(&outside, world, t, path);
    check(path.kind == 2 && path.gain < windowGain && path.apertureArea < windowArea,
          "The same solver finds a smaller opening and attenuates it more");
    house.apertureWidth = 1600;
    house.apertureBottom = 0;
    house.apertureTop = 2600;
    now += 34;
    re4path(&outside, world, t, path);
    check(path.kind == 2 && path.gain > windowGain && path.apertureArea > windowArea,
          "A full-height doorway passes more energy than a smaller window");
    listener = {-2350, 0, 1625};
    const Point3 alignedOutside{2350, 1500, 1625};
    now += 150;
    re4room(&listener, world, t);
    re4path(&alignedOutside, world, t, path);
    check(path.kind == 2, "A direct source outside still arrives through the doorway");
    const float forwardGain = path.gain;
    const float closeAmbient = state.ambientGain;
    listener.x = -3900;
    now += 150;
    re4room(&listener, world, t);
    re4path(&alignedOutside, world, t, path);
    check(path.kind == 2 && path.gain < forwardGain && state.ambientGain < closeAmbient,
          "The apparent area and voice transmission decrease further from the same opening");
    listener.x = 2350;
    const Point3 alignedInside{-2350, 1500, 1625};
    now += 150;
    re4room(&listener, world, t);
    re4path(&alignedInside, world, t, path);
    check(path.kind == 2 && std::abs(path.gain - forwardGain) < .02f,
          "A direct path through an opening has similar transmission in both directions");
    listener = {-2350, 0, 0};
    now += 150;
    re4room(&listener, world, t);
    house.aperture = false;
    now += 150;
    re4room(&listener, world, t);
    check(state.solidAngle == 0 && state.ambientGain == 0,
          "A sealed enclosure admits no diffuse exterior atmosphere");
    re4path(&outside, world, t, path);
    check(path.kind == 1 && path.gain == t.externalWall, "Closed window blocks the audible exterior path");
    house.partition = true;
    now += 34;
    const Point3 inOtherRoom{-450, 1500, 0};
    re4path(&inOtherRoom, world, t, path);
    check(path.kind == 1 && path.gain == t.internalWall, "An internal partition occludes a nearby voice");
    now += 34;
    re4path(&outside, world, t, path);
    check(path.kind == 1 && path.gain < t.externalWall, "Two intervening walls compound transmission loss");
    house.partition = false;
    const Point3 nearby{-3400, 1500, 0};
    re4path(&nearby, world, t, path);
    check(path.kind == 0 && path.gain == 1, "A clear path in the same room retains the authored gain");
    house.depth = 8500;
    now += 150;
    re4room(&listener, world, t);
    check(state.space.decay > smallDecay, "Larger room has longer calculated decay");
    const Point3 openAir{3000, 0, 0};
    now += 150;
    re4room(&openAir, world, t);
    const float exteriorWet = state.space.wet;
    const float exteriorDecay = state.space.decay;
    check(state.roomProfile == 1 && exteriorWet > .20f && exteriorWet < t.closedWet,
          "Exterior surfaces feed audible reflection parameters");
    const Point3 meadow{30000, 0, 0};
    now += 150;
    re4room(&meadow, world, t);
    check(state.roomProfile == 0 && state.space.wet > .20f &&
          state.space.wet < exteriorWet && state.space.decay < exteriorDecay && state.ambientGain == 1,
          "Open field ground return is shorter and quieter than beside a building");
    house.depth = 80000;
    const Point3 underCover{-22000, 0, 0};
    now += 150;
    re4room(&underCover, world, t);
    check(state.roomProfile == 2 && state.space.wet < t.closedWet && state.ambientGain == 1,
          "A large canopy adds reflection without the tail of four nearby walls");
    house.exteriorBarrier = true;
    listener = {12000, 0, 0};
    const Point3 beyondBarrier{16000, 1500, 0};
    now += 150;
    re4room(&listener, world, t);
    re4path(&beyondBarrier, world, t, path);
    check(path.kind == 3 && path.arrival.y >= 2000 && path.length > 4000 && path.gain > .33f,
          "The outdoor path goes over a low barrier and retains an audible arrival");
    const unsigned nearVoice = re4rge(8965, 0, 100);
    const unsigned middleVoice = re4rge(16243, 0, 100);
    const unsigned farVoice = re4rge(25402, 0, 100);
    check(nearVoice > middleVoice && middleVoice > farVoice && farVoice > 0,
          "The voice envelope is audible and decreases over the three recorded distances");
    check(re4rge(2500, 51, 100) == 51 && re4rge(25000, 0, 0) == 0 &&
          re4rge(-1, 73, 100) == 73,
          "Near-field levels, disabled channels and invalid distances are preserved");
    const unsigned quietVoice = re4rge(23240, 0, 15);
    check(re4rge(1800, 0, 55) >= 4 && re4rge(1800, 0, 0) == 0,
          "Near curve gaps preserve a live voice and respect disabled channels");
    check(static_cast<unsigned>(quietVoice * .42f + .5f) >= 3 &&
          re4rge(45000, 0, 15) < quietVoice && re4rge(80000, 0, 15) == 0,
          "Partial cover leaves a quiet voice above the lifetime sentinel at 23 meters");
    for (unsigned rate : {30u, 60u, 120u, 180u, 240u}) {
        MotionAudioState motion{};
        unsigned plays = 0;
        for (unsigned frame = 0; frame < rate; ++frame) {
            const float phase = frame * 30.f / rate;
            if (phase >= 9.7f && phase < 10.3f)
                plays += re4evt(motion, &house, 12, phase, 1000 * frame / rate);
        }
        check(plays == 1, "A marker plays once while fractional animation frames cross it");
        check(re4evt(motion, &house, 13, 10, 340) == 1 &&
              re4evt(motion, &listener, 12, 10, 340) == 1 &&
              re4evt(motion, &house, 12, 9.72f, 341) == 1,
              "Separate markers, actors and animation rewinds can each play");
    }
    MotionAudioState steps{};
    Point3 firstFoot{0, 0, 0}, anotherFoot{100, 0, 0};
    for (unsigned frame = 0; frame < 6; ++frame) {
        firstFoot.x += 20;
        re4fot(steps, &firstFoot, 2, frame * 6);
    }
    check(steps.footsteps == 1 && steps.repeatedFootsteps == 5 &&
          re4fot(steps, &anotherFoot, 2, 31) == 1 && re4fot(steps, &firstFoot, 3, 31) == 1 &&
          re4fot(steps, &firstFoot, 2, 300) == 1,
          "The native footstep keeps one impact per foot and permits another actor or a new step");
    std::printf("PASS aperture area, two walls, four room profiles and voice levels %u/%u/%u\n",
                nearVoice, middleVoice, farVoice);
}
