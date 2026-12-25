// Wings on six bones and clothes that can be changed: for a model whose wing bones rest where wardrobedata.h has them.
// Each outfit hangs on copies of the body's bones. The one worn follows the body, the other one is drawn together to a point inside it.
#pragma once
#include "wardrobedata.h"
#include <cmath>
namespace wardrobe {
using namespace tail;
struct Input {
    V speed, speedUp;      // in the file's axes: x left, y back, z up
    float dt, turn;        // seconds; radians to the left since the last time
    bool limp;
    float amount;          // the slider, 1 = normal
};
constexpr float kPull[3] = {8.5f, 7.f, 6.f}, kStop = 0.34f, kDeg = 1 / 57.29578f;
constexpr float kBackLow = -10 * kDeg, kBackHigh = 26 * kDeg, kLiftLow = -9 * kDeg, kLiftHigh = 42 * kDeg;   // the first joint; the next two a share of it
constexpr float kShare[3] = {1.f, 0.55f, 0.45f};

// Both wings: every joint turns about the up axis (back) and the back axis (lift), on damped springs.
struct Flight {
    bool live = false;
    float back[2][3]{}, vBack[2][3]{}, lift[2][3]{}, vLift[2][3]{};
    float clock = 0;
    void reset() { *this = Flight{}; }
    void step(const Input& in) {
        if (!live || !(in.dt > 0) || in.dt > 0.3f) { const float c = clock; reset(); clock = c, live = true; return; }
        auto held = [](float x, float a, float b) { return std::fmax(a, std::fmin(b, x)); };
        const float pace = std::sqrt(in.speed.x * in.speed.x + in.speed.y * in.speed.y), fall = held(-in.speed.z - 3.5f, 0, 7);
        const float turn = held(in.turn, -0.25f, 0.25f), kick = held(in.speedUp.y, -1.2f, 1.2f), hop = held(in.speedUp.z, -1.5f, 1.5f), sideways = held(in.speedUp.x, -1.2f, 1.2f);
        for (int s = 0; s < 2; ++s) {
            const float side = s ? -1.f : 1.f;
            for (int j = 0; j < 3; ++j) {   // what the body does leaves the wings behind
                const float a = in.limp ? 0.3f : in.amount;
                vBack[s][j] += (-side * turn * 5.f - kick * 0.5f - side * sideways * 0.f) * kShare[j] * a;
                vLift[s][j] += (-hop * 0.55f - side * sideways * 0.35f) * kShare[j] * a;
            }
        }
        const int n = std::max(1, int(std::ceil(in.dt * 120)));
        const float h = in.dt / float(n);
        for (int k = 0; k < n; ++k) {
            clock = std::fmod(clock + h, 1000.f);
            for (int s = 0; s < 2; ++s)
                for (int j = 0; j < 3; ++j) {
                    const float late = float(j) * 0.55f + float(s) * 0.12f, w = kPull[j];
                    float toBack = 0, toLift = -5 * kDeg;
                    if (!in.limp) {
                        const float breath = std::sin(clock * 1.7f - late), rush = std::fmin(1.f, pace / 6);
                        toBack = (std::fmin(15.f, 2.2f * pace) + breath * 1.0f + rush * 1.6f * std::sin(clock * 9.f - late * 2)) * kDeg * in.amount;
                        toLift = (breath * 2.4f + 6.f * fall + rush * 1.8f * std::sin(clock * 10.5f - late * 2)) * kDeg * in.amount;
                    }
                    const float lo[2] = {kBackLow * kShare[j], kLiftLow * kShare[j]}, hi[2] = {kBackHigh * kShare[j], kLiftHigh * kShare[j]};
                    float *x[2] = {&back[s][j], &lift[s][j]}, *v[2] = {&vBack[s][j], &vLift[s][j]};
                    const float to[2] = {toBack * kShare[j], toLift * kShare[j]};
                    for (int a = 0; a < 2; ++a) {
                        *v[a] += (w * w * (held(to[a], lo[a], hi[a]) - *x[a]) - 2 * kStop * w * *v[a]) * h;
                        *x[a] += *v[a] * h;
                        if (*x[a] < lo[a]) *x[a] = lo[a], *v[a] = std::fmax(0.f, *v[a]);
                        if (*x[a] > hi[a]) *x[a] = hi[a], *v[a] = std::fmin(0.f, *v[a]);
                    }
                }
        }
    }
    // Where wing S's three joints go, in the file's axes against the chest: turns to put before the rest ones, and places.
    void place(int s, Place out[3]) const {
        Q q{0, 0, 0, 1};
        V at = kWing[s].place[0];
        const float side = s ? -1.f : 1.f;
        for (int j = 0; j < 3; ++j) {
            const float a = side * back[s][j] / 2, b = -side * lift[s][j] / 2;
            q = norm(mul(q, mul(Q{0, 0, std::sin(a), std::cos(a)}, Q{0, std::sin(b), 0, std::cos(b)})));
            out[j] = {q, at};
            if (j < 2) at = at + rot(q, kWing[s].place[j + 1] - kWing[s].place[j]);
        }
    }
};
}  // namespace wardrobe
