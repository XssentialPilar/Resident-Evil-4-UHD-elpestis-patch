#pragma once

struct Point3 { float x, y, z; };
using CollisionRay = void* (__attribute__((thiscall))*)(void*, const Point3*, const Point3*, unsigned, unsigned);
using GetTick = unsigned (__attribute__((stdcall))*)();

struct AcousticPath {
    Point3 arrival;
    float gain;
    unsigned kind; // 0 direct, 1 covered, 2 opening, 3 outdoor diffraction.
    float length, apertureArea;
};

struct AcousticSample {
    Point3 source, listener;
    AcousticPath result;
    unsigned time, room, initialized;
};

struct AcousticRoom {
    Point3 origin;
    float decay, earlyMs, lateMs, wet, density;
    unsigned time, roof, room, initialized;
};

struct AcousticState {
    AcousticRoom space;
    AcousticSample samples[32];
    unsigned next, direct, walls, openings, rays, roomUpdates;
    float reverbDecay, earlyDelay, lateDelay, reverbDensity, roomSize;
    unsigned effectUpdates, effectError, sampleRate;
    unsigned exteriorDiffractions, roomProfile;
    float earlySpread, reflectivity, openingLoss;
    float floorArea, roomVolume, solidAngle, ambientGain;
    Point3 ambientDirection;
    unsigned ambientCommand, ambientReads, ambientErrors, duplicateStarts, starts, startErrors;
    void* lastAtmosphere[8];
    unsigned lastAmbientCommand[8];
    float appliedAmbient, appliedBearing;
    unsigned ambientTick, lastSpeakerMask;
};

struct AcousticWorld {
    CollisionRay cast;
    void* mesh;
    GetTick tick;
    const Point3* listener;
    AcousticState* state;
    unsigned room;
    const float* viewForward = nullptr;
};

struct AcousticTuning {
    float one, half, millimeter, head, endpointGap, roofRange, roomRange, roomFloorRange;
    float apertureOffsets[5], apertureRise;
    float externalWall, internalWall, apertureLoss, pathNear;
    float closedDecayFactor, closedDecayMax, closedDecayMin, openDecay, airSpeed;
    float openWet, closedWet, earlyMin, earlyMax, densityMax, smooth, feetPerMeter;
};

struct ReverbParameters {
    float wetDryMix;
    unsigned reflectionDelay;
    unsigned char reverbDelay, rearDelay, positionLeft, positionRight, matrixLeft, matrixRight;
    unsigned char earlyDiffusion, lateDiffusion, lowGain, lowCutoff, highGain, highCutoff;
    float roomFilterFrequency, roomFilterMain, roomFilterHigh, reflectionsGain, reverbGain;
    float decayTime, density, roomSize;
};
static_assert(sizeof(ReverbParameters) == 52);
static_assert(sizeof(AcousticPath) == 28);
static_assert(sizeof(AcousticState) == 2304);
static_assert(__builtin_offsetof(AcousticState, direct) == 2100);
static_assert(__builtin_offsetof(AcousticState, effectUpdates) == 2140);
static_assert(__builtin_offsetof(AcousticState, sampleRate) == 2148);

extern "C" void re4path(const Point3* source, const AcousticWorld& world,
                         const AcousticTuning& tuning, AcousticPath& path);
extern "C" void re4room(const Point3* listener, const AcousticWorld& world,
                         const AcousticTuning& tuning);
extern "C" void re4verb(void* voice, const AcousticWorld& world, const AcousticTuning& tuning,
                         const ReverbParameters& defaults, float* outputGain);
extern "C" unsigned re4rge(float distance, unsigned authored, unsigned nominal);

struct NativeCue {
    int index;
    unsigned short cue, padding;
    void* object;
    unsigned active;
    unsigned short type, unused;
    unsigned bankCue;
};
static_assert(sizeof(NativeCue) == 24);

extern "C" unsigned re4dup(AcousticState& state, const unsigned char* request,
                            const unsigned char* gameSounds, const NativeCue* cues);
extern "C" int re4play(AcousticState& state, NativeCue& slot);
extern "C" void re4atm(AcousticState& state, const unsigned char* midi, const NativeCue* cues, unsigned mask);

struct MotionSoundEvent {
    const void* actor;
    unsigned site, tick;
    float phase;
};

struct Footstep {
    const Point3* source;
    Point3 origin;
    unsigned cue, tick;
};

struct MotionAudioState {
    unsigned accepted, repeated;
    MotionSoundEvent events[128];
    unsigned footsteps, repeatedFootsteps;
    Footstep feet[64];
};
static_assert(sizeof(MotionAudioState) <= 0x1000);

extern "C" unsigned re4evt(MotionAudioState& state, const void* actor, unsigned site,
                            float phase, unsigned now);
extern "C" unsigned re4fot(MotionAudioState& state, const Point3* source, unsigned cue, unsigned now);
