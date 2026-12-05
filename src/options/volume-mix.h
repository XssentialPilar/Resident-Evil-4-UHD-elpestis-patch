#pragma once
#include <algorithm>
#include <array>
#include <cmath>

struct DynamicMix {
    std::array<float, 4> gains{1, 1, 1, 1};
    float action = 0;
    float dialogue = 0;

    void update(float seconds, float activeEffectPower, bool firing, bool scene, bool dialogueActive)
    {
        const float impact = std::clamp((std::sqrt(activeEffectPower) - .55f) / 1.70f, 0.f, 1.f);
        const float actionTarget = std::max(impact, firing ? .75f : 0.f);
        action = approach(action, actionTarget, seconds, .18f, .85f);
        dialogue = approach(dialogue, dialogueActive ? 1.f : scene ? .5f : 0.f, seconds, .22f, .9f);

        const std::array<float, 4> targets{
            gain(-1.4f * action),
            gain(-.45f - 2.2f * action - 4.1f * dialogue),
            gain(-.8f * action - 2.3f * dialogue),
            1.f,
        };
        for (unsigned i = 0; i < gains.size(); ++i)
            gains[i] = approach(gains[i], targets[i], seconds, .65f, .23f);
    }

private:
    static float gain(float decibels)
    {
        return std::pow(10.f, decibels / 20.f);
    }

    static float approach(float current, float target, float seconds, float rise, float fall)
    {
        const float time = target > current ? rise : fall;
        return target + (current - target) * std::exp(-seconds / time);
    }
};
