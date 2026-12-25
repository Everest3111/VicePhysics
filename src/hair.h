// Ears, mane and hair: short chains of one or two joints on the head, each on damped springs, worked out in the skeleton's object space
// right after the game's pose, like the tail. Ears are firm and flick now and then; hair is softer, hangs and feels the wind.
#pragma once
#include "hairshape.h"
#include <algorithm>
namespace hair {
using namespace tail;

struct Shape {              // against the head, at rest
    Kind kind;
    int n;
    Place joint[2];
    V tip;
    V inward;               // towards the head's own axis: the way the hair would go into the neck
    V below, aside;         // down, and towards the chain's own side
    float down, side;       // how far it may go there, radians for the whole chain
    float own;              // a pair's left and right one differ a little, so they never swing quite alike: 1 left, -1 right, 0 no pair
    Q fold;                 // one joint's share of the turn that lays it down under a car's roof
};
struct Feel { float spring, damp, most, turn, push, weight, wind; };   // spring: radians a second; most: radians
constexpr Feel kFeel[] = {{24.f, 0.32f, 0.436f, 0.45f, 0.40f, 0.f, 1.5f},     // ears
                          {15.f, 0.36f, 0.523f, 0.55f, 0.55f, 0.6f, 1.0f},    // mane, back hair
                          {15.f, 0.36f, 0.523f, 0.55f, 0.55f, 0.6f, 1.0f},    // sides
                          {14.f, 0.34f, 0.610f, 0.55f, 0.60f, 0.6f, 1.0f}};   // front lock
constexpr float kInwards = 0.14f, kInwardsEar = 0.42f;   // the share of its length a piece may go inwards: 8 degrees, an ear 25
constexpr float kFoldEar = 85, kFoldHair = 25;           // degrees: ears back, mane and side pieces down (clean on both models)
constexpr float kPair = 0.75f;                           // with two joints each bends less, as their bends add up

// The shape lying down by SHARE (0 to 1): each joint takes its part of the turn, the next one is carried along.
inline Shape laid(const Shape& s, float share) {
    if (share <= 0 || s.kind == kLock) return s;
    const float half = std::acos(std::fmax(-1.f, std::fmin(1.f, s.fold.w))) * share, was = std::sqrt(s.fold.x * s.fold.x + s.fold.y * s.fold.y + s.fold.z * s.fold.z);
    if (was < 1e-5f) return s;
    const float k = std::sin(half) / was;
    const Q one{s.fold.x * k, s.fold.y * k, s.fold.z * k, std::cos(half)};
    Shape o = s;
    Q now = one;
    o.joint[0].q = norm(mul(now, s.joint[0].q));
    if (s.n > 1) {
        o.joint[1].t = o.joint[0].t + rot(now, s.joint[1].t - s.joint[0].t), now = mul(one, now);
        o.joint[1].q = norm(mul(now, s.joint[1].q)), o.tip = o.joint[1].t + rot(now, s.tip - s.joint[1].t);
    } else o.tip = o.joint[0].t + rot(now, s.tip - s.joint[0].t);
    o.down = s.down * (1 - share);
    return o;
}

struct Input {
    Place head;
    Q upright;              // the head's turn at rest
    float turn, dt, loose;  // loose: 1 normal, 0 stiff
    float settle = 1, bend = 1, wind = 1;   // shares of the normal damping, bend and wind
    float stiff = 1;        // the springs' strength
    bool floaty = false;    // the looser way, see tail::floatOf
    float flutter = 1;      // how much the wind makes it flutter; how far it lays it back stays
    float bounce = 1;       // how much of the head's own bobbing (steps) it feels: 0 it is carried along
    V speedUp, speed;       // object axes, metres a second; speed: how the air goes past, 0 in a closed vehicle
    bool limp;
    float flick;            // an ear's own flick now, metres a second
};

struct Chain {
    V p[3], v[3];
    Q was{0, 0, 0, 1};      // the head's turn a frame ago
    bool live = false;
    float bent = 0;         // the most any joint was bent, radians
    float gust = 0, waver = 0;   // where its fluttering is, and how much of it there is

    bool step(const Shape& s, const Input& in, Place* out) {
        Feel f = kFeel[s.kind];
        if (in.floaty) {   // weaker springs that swing out less; what it feels of the steps goes down with it (they ignore part of the walking there as well)
            const Float to = s.kind == kEar ? kFloatEar : kFloatHair;
            f.spring = (s.kind == kEar ? to.spring / 1.5f : to.spring) * in.settle, f.damp = to.damp / std::fmax(0.1f, in.settle);   // Settle Speed: sooner back, see tail.h
        }
        const V rest[3] = {s.joint[0].t, s.n > 1 ? s.joint[1].t : s.tip, s.tip};
        const V root = in.head.t + rot(in.head.q, rest[0]);
        if (!ok(root)) return live = false;
        if (in.loose <= 0.01f) {   // stiff: at rest on the head, whatever the animation does with these bones
            live = false;
            for (int i = 0; i < s.n; ++i) out[i] = {norm(mul(in.head.q, s.joint[i].q)), in.head.t + rot(in.head.q, s.joint[i].t)};
            return true;
        }
        if (live && (in.dt > 0.3f || len(root - p[0]) > 0.6f)) live = false;
        if (!live) {
            for (int i = 0; i <= s.n; ++i) p[i] = in.head.t + rot(in.head.q, rest[i]), v[i] = {0, 0, 0};
            gust = float(s.kind) + 40 * rest[0].x, waver = 0, was = in.head.q;
            live = true;
        }
        const float dt = std::fmin(in.dt, 1.f / 12), most = f.most * (s.n > 1 ? kPair : 1.f) * in.bend * std::fmin(1.f, in.loose), w = f.spring * (1 + 0.07f * s.own) * in.stiff / std::sqrt(in.loose);
        const int steps = dt > 0.0005f ? int(std::ceil(dt * 240)) : 0;
        if (steps) {
            const float h = dt / float(steps), a = std::fmax(-0.6f, std::fmin(0.6f, in.turn)) * f.turn / float(steps), ca = std::cos(-a), sa = std::sin(-a);
            const V down{0, 0, -9.8f};
            const Q lean = mul(in.head.q, conj(in.upright));
            V force = in.limp ? V{0, 0, 0} : (down - rot(lean, down)) * f.weight;
            // The wind lays it back, less and less the faster it gets, and makes it flutter, each piece in its own time.
            const float fast = len(in.speed), blow = fast / (1 + fast / 25);
            V air{0, 0, 0}, across{0, 0, 0};
            if (fast > 0.1f) {
                gust += dt * 6.2831853f * (1.6f + 0.12f * blow);
                if (gust > 62.831853f) gust -= 62.831853f;
                const V dir = in.speed * (-1 / fast);
                const float flutter = in.flutter * std::fmax(0.f, std::fmin(1.f, (blow - 2) / 6));
                air = dir * (blow * f.wind * in.wind), across = cross(V{0, 0, 1}, air) * (0.30f * flutter);
                waver = 0.35f * flutter;
            }
            V kick = in.speedUp * (-f.push * (0.4f + 0.6f * std::fmin(1.f, in.bounce)) / float(steps));
            if (const float l = len(kick), top = 1.2f / float(steps); l > top) kick = kick * (top / l);
            // The steps come at about the hair's own rhythm and would swing it up more and more: less of them, and a firmer brake.
            const float calm = 1 - std::fmin(1.f, in.bounce);
            // A short piece turns further for the same push, so it feels less of the steps still.
            V along[3]{};
            const V from = p[0], way = root - from, inward = rot(in.head.q, s.inward), below = rot(in.head.q, s.below), aside = rot(in.head.q, s.aside);
            const float inMost = s.kind == kEar ? kInwardsEar : kInwards, downMost = std::sin(s.down / float(s.n)), sideMost = std::sin(s.side / float(s.n));
            const float keep = std::exp(-2 * f.damp * (1 - 0.10f * s.own) * (1 + 0.8f * calm - 0.3f * std::fmax(0.f, in.bounce - 1)) * in.settle * w * h);
            // An ear that feels less of the head's bobbing is carried along with the head's nodding by the same share.
            if (const float with = 1 - std::fmin(1.f, in.bounce); s.kind == kEar && with > 0.001f) {
                Q d = mul(in.head.q, conj(was));
                if (d.w < 0) d = {-d.x, -d.y, -d.z, -d.w};
                const Q part = norm(Q{d.x * with, d.y * with, d.z * with, 1 - with + d.w * with});
                for (int i = s.n; i >= 1; --i) p[i] = p[0] + rot(part, p[i] - p[0]);
            }
            was = in.head.q;
            V windOn[3]{};
            for (int i = 1; i <= s.n; ++i) {
                const float at = gust - 0.9f * float(i), size = std::fmin(2.f, len(rest[i] - rest[i - 1]) / 0.15f);   // a longer piece catches more
                const float feels = s.kind == kEar ? 1.f : std::fmin(1.f, size);
                along[i] = (root - p[0]) * ((1 - std::fmin(1.f, in.bounce) * feels) / float(steps));
                windOn[i] = (air * (1 + waver * std::sin(at)) + across * std::sin(0.7f * at + 1)) * size;
            }
            for (int n = 1; n <= steps; ++n) {
                p[0] = from + way * (float(n) / float(steps));
                Q frame = in.head.q;
                for (int i = 1; i <= s.n; ++i) {
                    const V r = rest[i] - rest[i - 1], aim = rot(frame, r), want = p[i - 1] + aim;
                    const float long_ = len(r);
                    const V q = V{ca * p[i].x - sa * p[i].y, sa * p[i].x + ca * p[i].y, p[i].z} + along[i];
                    V u = v[i] + kick + (force + windOn[i]) * h + (want - q) * (w * w * h);
                    if (n == 1 && in.flick != 0) u = u + inward * -in.flick;
                    u = u * keep;
                    V d = q + u * h - p[i - 1];
                    if (len(d) < 1e-5f) d = aim;
                    if (const float in_ = dot(d, inward) / std::fmax(len(d), 1e-5f) * long_ - dot(aim, inward); in_ > inMost * long_) d = d - inward * (in_ - inMost * long_);
                    if (const float l = len(d), off = dot(d, below) / l * long_ - dot(aim, below); off > downMost * long_) d = d - below * ((off - downMost * long_) * l / long_);
                    if (const float l = len(d), off = dot(d, aside) / l * long_ - dot(aim, aside); off > sideMost * long_) d = d - aside * ((off - sideMost * long_) * l / long_);
                    const float c = dot(d, aim) / (std::fmax(len(d), 1e-5f) * long_);
                    if (c < std::cos(most)) {
                        const Q full = arc(aim, d);
                        const float half = std::acos(std::fmin(1.f, std::fabs(full.w))), sh = std::sin(half);
                        const float k = sh > 1e-5f ? std::sin(most / 2) / sh : 0.f;
                        d = sh > 1e-5f ? rot(Q{full.x * k, full.y * k, full.z * k, std::cos(most / 2)}, aim) : aim;
                    }
                    d = d * (long_ / std::fmax(len(d), 1e-5f));
                    const V nq = p[i - 1] + d;
                    v[i] = (nq - q) * (1 / h);
                    if (const float sp = len(v[i]); sp > 6) v[i] = v[i] * (6 / sp);
                    p[i] = nq;
                    frame = norm(mul(arc(aim, d), frame));
                }
            }
        }
        for (int i = 0; i <= s.n; ++i) if (!ok(p[i]) || !ok(v[i])) return live = false;
        const V shift = root - p[0];
        Q frame = in.head.q;
        for (int i = 0; i < s.n; ++i) {
            const V aim = rot(frame, rest[i + 1] - rest[i]), d = p[i + 1] - p[i];
            bent = std::fmax(bent, std::acos(std::fmax(-1.f, std::fmin(1.f, dot(aim, d) / (len(aim) * std::fmax(len(d), 1e-6f))))));
            frame = norm(mul(arc(aim, d), frame));
            out[i] = {norm(mul(frame, s.joint[i].q)), p[i] + shift};
        }
        return true;
    }
};
}  // namespace hair
