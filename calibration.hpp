// Copyright (C) 2026 SideQuestMentality
// SPDX-License-Identifier: GPL-2.0-or-later
#pragma once
#include <algorithm>
#include <array>
#include <cmath>
#include <optional>

namespace calibration {
constexpr int throttle = 3;
constexpr std::array<const wchar_t*,6> names{
    L"Stick X", L"Stick Y", L"Twist", L"Throttle", L"Mini X", L"Mini Y"
};

struct Axis {
    float low = 0, center = .5f, high = 1;
    unsigned inner = 0, outer = 0, exponent = 100, inverted = 0;

    bool valid() const {
        return low >= 0 && low < center && center < high && high <= 1 &&
               inner <= 40 && outer <= 40 && exponent >= 25 && exponent <= 300 && inverted <= 1;
    }

    float adjust(float raw, bool unipolar) const {
        if (low == 0 && high == 1 && center == .5f && !inner && !outer && exponent == 100)
            return inverted ? 1.f-raw : raw;
        // Calibrate the two halves independently for off-center springs.
        const float value = unipolar ? std::max(0.f,(raw-low)/(high-low)) :
            (raw-center)/(raw < center ? center-low : high-center);
        const float magnitude = std::clamp((std::abs(value)*100.f-inner)/(100.f-inner-outer),0.f,1.f);
        const float curved = exponent == 100 ? magnitude : std::pow(magnitude,exponent*.01f);
        const float result = unipolar ? curved : .5f + .5f*std::copysign(curved,value);
        return inverted ? 1.f-result : result;
    }
};

using Settings = std::array<Axis,6>;
using Values = std::array<std::optional<float>,6>;

inline Values adjusted(const Values& raw, const Settings& settings) {
    Values result = raw;
    for (int i = 0; i < 6; ++i) {
        if (raw[i]) result[i] = settings[i].adjust(*raw[i],i == throttle);
    }
    return result;
}

struct Sweep {
    Values centers, minimum, maximum;
    unsigned accepted = 0;

    void begin(const Values& rest) {
        centers = minimum = maximum = rest;
        accepted = 0;
    }

    void observe(int i, float v) {
        if (!centers[i]) return;
        minimum[i] = std::min(*minimum[i],v);
        maximum[i] = std::max(*maximum[i],v);
    }

    unsigned apply(Settings& target) {
        accepted = 0;
        for (int i = 0; i < 6; ++i) {
            if (!centers[i]) continue;
            const float lo = *minimum[i], hi = *maximum[i];
            const float mid = i == throttle ? (lo + hi)*.5f : *centers[i];
            // Ignore incidental motion and axes that only moved one way.
            if (hi-lo < .5f || mid-lo < .15f || hi-mid < .15f) continue;
            target[i].low = lo;
            target[i].center = mid;
            target[i].high = hi;
            accepted |= 1u << i;
        }
        return accepted;
    }
};
} // namespace calibration
