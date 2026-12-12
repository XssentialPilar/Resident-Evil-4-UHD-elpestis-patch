#pragma once
#include <windows.h>
#include <cmath>

// USB DualSense has two actuator channels in addition to the front audio pair.
// Synthesize a bounded, smoothed waveform from the original game's two motors.
struct ActuatorSignal {
    float phase[2]{}, gain[2]{};
    void render(float* dst, unsigned frames, WORD low, WORD high)
    {
        const float target[] = {low * (.18f/65535.f), high * (.13f/65535.f)};
        constexpr float turn = 6.28318531f;
        constexpr float step[] = {turn*76.f/48000.f,turn*154.f/48000.f};
        for (unsigned i=0;i<frames;++i) {
            *dst++=0;
            *dst++=0;
            for (int k=0;k<2;++k) {
                gain[k]+=(target[k]-gain[k])*.006f;
                if (gain[k]<1e-7f) gain[k]=0;
                *dst++=gain[k]*std::sin(phase[k]);
                phase[k]+=step[k];
                if (phase[k]>=turn) phase[k]-=turn;
            }
        }
    }
};

struct UsbHaptics;
UsbHaptics* openActuators(const char* path);
void closeActuators(UsbHaptics*& stream);
void driveActuators(UsbHaptics* stream, WORD low, WORD high);
void updateActuators(UsbHaptics*& stream);
