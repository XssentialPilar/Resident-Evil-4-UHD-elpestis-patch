#pragma once

struct AspectState {
    unsigned width, height;
    float aspect, fitX, fitY, camera;
    double worldWidth, uiWidth, effect;
    unsigned changes, uiCalls, mediaCalls;
    float focalScale;
    unsigned perspectiveCalls, frustumCalls, hudCalls, apertureSkips;
    unsigned backdropDraws;
    float hudRight, hudBottom;
    unsigned sceneApertureSkips;
};

struct AspectReference {
    double fullWidth, fullHeight, cameraCalibration, effectNumerator;
    float unit, half;
};

struct UiPoint {
    float x, y, z;
};

// Only the fields consumed by the immediate native sprite renderer are named.
struct UiSprite {
    unsigned char flags, unitNumber, group, mark, shape;
    unsigned char headerPadding[3];
    float transform[12];
    unsigned char drawParameters[0xac - 0x38];
    UiPoint corners[4];
    unsigned char material[0x11c - 0xdc];
    float u0, u1, v0, v1;
    unsigned char animation[0x144 - 0x12c];
};

using DrawUiSprite = void (*)(const UiSprite*);

static_assert(__builtin_offsetof(AspectState, changes) == 48);
static_assert(__builtin_offsetof(AspectState, mediaCalls) == 56);
static_assert(__builtin_offsetof(AspectState, focalScale) == 60);
static_assert(__builtin_offsetof(AspectState, frustumCalls) == 68);
static_assert(__builtin_offsetof(AspectState, hudCalls) == 72);
static_assert(__builtin_offsetof(AspectState, apertureSkips) == 76);
static_assert(__builtin_offsetof(AspectState, backdropDraws) == 80);
static_assert(__builtin_offsetof(AspectState, hudRight) == 84);
static_assert(__builtin_offsetof(AspectState, hudBottom) == 88);
static_assert(__builtin_offsetof(AspectState, sceneApertureSkips) == 92);
static_assert(__builtin_offsetof(UiSprite, corners) == 0xac);
static_assert(__builtin_offsetof(UiSprite, u0) == 0x11c);
static_assert(sizeof(UiSprite) == 0x144);
static_assert(__builtin_offsetof(AspectReference, unit) == 32);
