// The tail: six joints on a damped spring chain, worked out in the skeleton's own (object) space right after the game's pose.
//
// Shape: read from the model. The model's skeleton has six spare hip bones set along the tail; where they rest against SKEL_Pelvis is the
// tail's shape. A character without that has them all at the hips, and nothing is done.
// Movement: each piece wants the angle it has at rest against the piece before it, pulled there by a spring; the body's changes of
// speed and its turns push the tail the other way; when the hips are tilted (a fall) the weight pulls too.
#pragma once
#include <cmath>
#include <cstdint>
#include <cstring>

namespace tail {

struct V { float x, y, z; };
struct Q { float x, y, z, w; };
inline V operator+(V a, V b) { return {a.x + b.x, a.y + b.y, a.z + b.z}; }
inline V operator-(V a, V b) { return {a.x - b.x, a.y - b.y, a.z - b.z}; }
inline V operator*(V a, float k) { return {a.x * k, a.y * k, a.z * k}; }
inline float dot(V a, V b) { return a.x * b.x + a.y * b.y + a.z * b.z; }
inline V cross(V a, V b) { return {a.y * b.z - a.z * b.y, a.z * b.x - a.x * b.z, a.x * b.y - a.y * b.x}; }
inline float len(V a) { return std::sqrt(dot(a, a)); }
inline Q mul(Q a, Q b) {
    return {a.w * b.x + a.x * b.w + a.y * b.z - a.z * b.y, a.w * b.y - a.x * b.z + a.y * b.w + a.z * b.x,
            a.w * b.z + a.x * b.y - a.y * b.x + a.z * b.w, a.w * b.w - a.x * b.x - a.y * b.y - a.z * b.z};
}
inline Q conj(Q q) { return {-q.x, -q.y, -q.z, q.w}; }
inline Q norm(Q q) {
    const float l = std::sqrt(q.x * q.x + q.y * q.y + q.z * q.z + q.w * q.w);
    return l > 1e-9f ? Q{q.x / l, q.y / l, q.z / l, q.w / l} : Q{0, 0, 0, 1};
}
inline V rot(Q q, V v) {
    const V u{q.x, q.y, q.z}, t = cross(u, v) * 2.f;
    return v + t * q.w + cross(u, t);
}
inline bool ok(V a) { return std::isfinite(a.x) && std::isfinite(a.y) && std::isfinite(a.z); }
// The shortest turn from A to B (any length).
inline Q arc(V a, V b) {
    const float la = len(a), lb = len(b);
    if (la < 1e-6f || lb < 1e-6f) return {0, 0, 0, 1};
    a = a * (1 / la), b = b * (1 / lb);
    const V c = cross(a, b);
    const float d = dot(a, b);
    if (d < -0.9999f) return {1, 0, 0, 0};
    return norm(Q{c.x, c.y, c.z, 1 + d});
}

constexpr int N = 6;                 // joints; the last piece ends in a tip as long as the one before it
struct Place { Q q; V t; };          // a turn and a place
struct Shape {                       // against the hips, at rest
    Place joint[N];
    V tip;
    float ground;                    // object-space height the tail may not go under (when upright)
};

// How it moves. Stiff near the hips, soft at the tip.
constexpr float kFirst = 16.0f, kLast = 9.0f;   // spring, radians a second
constexpr float kDamp = 0.45f;                  // share of critical damping
constexpr float kHold = 0.45f, kHoldLimp = 0.10f;  // how much a joint is drawn to its rest place on the body, not only to its rest angle
constexpr float kTurn = 0.90f;                  // share of the body's turns: most, so the tail is left behind like a whip
constexpr float kSide = 0.55f, kSideHold = 0.08f, kSideDamp = 0.42f;  // sideways it is loose: spring share, hold, damping
constexpr float kPush = 0.45f, kPushCar = 0.10f;  // share of the body's own movement the tail feels
constexpr float kBend = 0.75f;                  // the most a joint may bend from its rest, radians
constexpr float kFall = 0.45f;                  // spring share in a ragdoll: limp
constexpr float kCalm = 0.30f;                  // seconds: the tail follows the hips' tilt this slowly, so it doesn't seesaw with every step
constexpr float kRoot = 0.80f;                  // the most the tail's root may stand off the hips' own direction, radians
constexpr float kHipSway = 0.25f;               // share of the hips' own turning left and right in a walk that the tail is steered by (its swinging adds to it)
constexpr float kWet = 0.45f;                   // in water: spring share. Slack, it floats (no weight)
constexpr float kHoldWet = 0.30f;               // how much each joint is drawn to the line behind the body
constexpr float kDampWet = 0.75f;               // the water brakes it: it glides, it doesn't bounce
constexpr float kSwayWet = 2.8f;                // its slow sweeping in water, more the faster the body swims
#ifdef TAIL_NO_SWAY
constexpr float kSway = 0;                      // for tests that measure against the rest shape
#else
constexpr float kSway = 0.050f;                 // the slow swaying of its own, radians a joint; it runs down the tail as a wave
#endif
constexpr float kStep = 1.f / 240.f;
// A quick turn sets the tail loose: for a while the springs hardly hold it, it is left behind and drifts after the body, almost weightless.
constexpr float kSpinLow = 1.2f, kSpinHigh = 3.2f;   // radians a second: turning slower than the first changes nothing (a walk's swaying), from the second on it is all loose
constexpr float kSlackSide = 1.6f, kSlackUp = 0.5f;  // how much weaker the springs get, sideways and up
constexpr float kSlackOff = 1.6f;                    // seconds in which they come back

// What the player can change while playing (the page in Kerosene's menu). All 1 (hipSway: kHipSway, bend: kBend) = the values above.
struct Tune {
    float stiff = 1;                 // the springs' strength
    float swing = 1;                 // looseness sideways
    float settle = 1;                // damping
    float idle = 1;                  // its own swaying on land
    float hipSway = kHipSway;
    float bend = kBend;
    float wet = 1;                   // looseness in water
    float loosen = 1;                // how loose a quick turn makes it
    float wind = 1;                  // how much of the ride's wind it feels
    bool floaty = false;             // the other way to move, below
};

// The floaty way: every joint gives way in every direction, and the air holds the tail back wherever the body goes. So it lifts and streams
// behind in a run, hangs when the body rises, rises when it falls, and glides back to rest without swinging on. Our own workings; the numbers
// come from laying this tail over a video of the same avatar elsewhere (side view, 13 seconds of walking, stopping and jumping): the
// mismatch fell from 0.21 to 0.095, and every start of the search ended at the same place.
struct Float { float spring, damp; };                         // radians a second; share of critical damping
constexpr Float kFloatTail{30.f, 1.25f};                      // (Settle Speed is 120 %, which makes it 1.5)
constexpr Float kFloatEar{17.f, 1.1f}, kFloatHair{12.f, 1.1f};   // not measured
constexpr float kFloatRoot = 1.20f, kFloatRest = 1.40f;       // the most a joint bends: 69 and 80 degrees
constexpr float kFloatDrag = 0.90f;                           // how much of the body's speed the air takes from it
constexpr float kFloatPush = 1.00f, kFloatHold = 0.05f, kFloatCalm = 0.15f, kFloatSlack = 0.f;

constexpr float kRideCalm = 0.9f;    // seconds: over so long the hips' rocking and the handlebar's wiggling are evened out on a ride
constexpr float kRideMost = 0.50f;    // but the tail's line stays this close to the hips' own, radians
// The wind of a ride, on a bike or a boat: the air holds the tail back as in the floaty way, but levels off with speed, or it would be a stick.
constexpr float kRideWind = 0.75f, kRideFull = 4.0f;    // share of the vehicle's speed; metres a second at which it feels half of it
constexpr float kGale = 0.30f;       // seconds in which the wind picks up and drops
constexpr float kRideDamp = 0.90f;    // the strokes come at the springs' own rhythm: a firm brake, or it swings up more and more
struct Input {
    Place hips;                      // object space
    bool open = false;               // sits on something without a roof: a bike, a boat
    bool limp, car;                  // (legs are left out: they would push the tail in every step)
    float turn;                      // the body turned so much since the last pass (radians, left positive)
    V speedUp;                       // and its speed changed so much, in object axes, metres a second
    float dt;
    V speed{0, 0, 0};                // how it moves now, in object axes (the floaty way: the air holds the tail back)
    float pace;                      // how fast the body goes, metres a second
    bool water;                      // swims
    Tune tune;
};

struct Chain {
    V p[N + 1], v[N + 1];
    bool live = false;
    void reset() { live = false; }

    // One pass. OUT gets each joint's object-space turn and place. False: the tail stays as the game posed it.
    bool step(const Shape& s, const Input& in, Place* out) {
        const V down{0, 0, -9.8f};
        const Tune& tune = in.tune;
        const bool airy = tune.floaty && !in.limp;
        // The sliders keep their meaning. So far over critical damping more brake would bring it back later, not sooner: Settle Speed makes the
        // springs quicker instead, and Turn Looseness is how much the air holds it back.
        const float quick = airy && !in.car ? 1 + (tune.settle / 1.2f - 1) * (1 - soak) : 1.f, drag = kFloatTail.damp * 1.2f / tune.settle * (0.4f + 0.6f * tune.loosen);
        const float bendAll = tune.bend, sideShare = airy ? 1.5f / tune.swing : kSide / tune.swing, wetShare = kWet / std::sqrt(tune.wet);   // much slacker and the sweeping no longer gets through to the tip
        const float swayBy = tune.idle * (1 - soak) + tune.wet * soak;
        V goal[N + 1];
        const Q real = in.hips.q;
        // Swimming: the tail lies in the line of the legs, away from the head. Standing it already points straight back, so when the body
        // lies flat the tail has nothing to turn; only what the body tips over further than flat (a dive) turns the tail with it. Tipped to the
        // side or onto the back, the tail goes along and hangs down.
        const bool wet = in.water && !in.limp && !in.car;
        Q trail = real;
        if (wet) {
            const Q lean = mul(real, conj(upright));
            const float yl = std::sqrt(lean.z * lean.z + lean.w * lean.w);
            if (yl > 0.35f || !live) yawOnly = yl > 0.01f ? Q{0, 0, lean.z / yl, lean.w / yl} : Q{0, 0, 0, 1};   // head down it can't be told: the last one stays
            V front = rot(upright, s.joint[0].t - s.tip);   // away from the tail; which way the model file looks doesn't matter
            front.z = 0, front = front * (1 / std::fmax(len(front), 0.05f));
            const V head = rot(lean, V{0, 0, 1});
            V axis = cross(V{0, 0, 1}, head);
            const float al = len(axis), forward = al > 0.05f ? dot(head, rot(yawOnly, front)) / al : 1.f;
            const float tip_ = std::acos(std::fmax(-1.f, std::fmin(1.f, head.z))), over = std::fmax(0.f, tip_ - 1.5708f * std::fmax(0.f, forward));
            const Q dive = over > 0 && al > 0.05f ? Q{axis.x / al * std::sin(over / 2), axis.y / al * std::sin(over / 2), 0, std::cos(over / 2)} : Q{0, 0, 0, 1};
            trail = norm(mul(dive, mul(yawOnly, upright)));
        }
        if (!live || in.dt > 0.3f) calm = real;
        else {
            const Q to = wet ? trail : real;
            if (calm.x * to.x + calm.y * to.y + calm.z * to.z + calm.w * to.w < 0) calm = {-calm.x, -calm.y, -calm.z, -calm.w};
            const float k = 1 - std::exp(-in.dt / (in.limp ? kCalm * 0.25f : airy ? kFloatCalm : kCalm));
            calm = norm(Q{calm.x + (to.x - calm.x) * k, calm.y + (to.y - calm.y) * k, calm.z + (to.z - calm.z) * k, calm.w + (to.w - calm.w) * k});
            // Only the tilt is calmed. The hips' turning about the upright axis goes through at once.
            const Q gap = mul(real, conj(calm));
            const float gl = std::sqrt(gap.z * gap.z + gap.w * gap.w);
            if (gl > 0.1f && !wet) calm = norm(mul(Q{0, 0, gap.z / gl, gap.w / gl}, calm));
            const Q off = mul(calm, conj(real));
            const float half = std::acos(std::fmin(1.f, std::fabs(off.w)));
            if (half > kRoot / 2) {
                const float m = std::sin(kRoot / 2) / std::sin(half) * (off.w < 0 ? -1.f : 1.f);
                calm = norm(mul(Q{off.x * m, off.y * m, off.z * m, std::cos(kRoot / 2)}, real));
            }
        }
        // How far the hips are turned from their average: that swing is made a little larger for the tail.
        const V ahead = rot(mul(calm, conj(upright)), V{0, 1, 0});
        const float yaw = yawNow = std::atan2(-ahead.x, ahead.y);
        if (!live || in.dt > 0.3f) yawMean = yawWas = yaw, spin = slack = 0;
        float own = yaw - yawWas;        // what the pose itself turned the hips since the last pass
        while (own > 3.14159265f) own -= 6.2831853f;
        while (own < -3.14159265f) own += 6.2831853f;
        yawWas = yaw;
        if (in.dt > 0.0005f && in.dt <= 0.3f) {
            spin += ((in.turn + own) / in.dt - spin) * (1 - std::exp(-in.dt / 0.12f));
            const float x = in.limp || in.car || wet ? 0.f : std::fmax(0.f, std::fmin(1.f, (std::fabs(spin) - kSpinLow) / (kSpinHigh - kSpinLow)));
            slack += (x - slack) * (1 - std::exp(-in.dt / (x > slack ? 0.06f : kSlackOff / tune.settle)));
        }
        const float free_ = slack * tune.loosen * (airy ? kFloatSlack : 1.f) / (std::fmax(0.5f, tune.stiff) * std::fmax(1.f, tune.settle)), softSide = 1 / (1 + kSlackSide * free_), softUp = 1 / (1 + kSlackUp * free_), light = 1 - 0.7f * std::fmin(1.f, free_);
        // the brake weakens less than the springs: it drifts, it doesn't swing on and on; but it never holds the tail away from its place
        auto brake = [&](float soft, float share) { return soft >= 1 ? 1.f : std::fmax(1.f, std::fmin(std::pow(soft, -0.42f), 1 / (tune.settle * share))); };
        const float brakeSide = brake(softSide, kSideDamp), brakeUp = brake(softUp, kDamp);
        float turnedBy = yaw - yawMean;
        while (turnedBy > 3.14159265f) turnedBy -= 6.2831853f;
        while (turnedBy < -3.14159265f) turnedBy += 6.2831853f;
        yawMean += turnedBy * (1 - std::exp(-in.dt / 0.8f));
        const float more = in.limp || in.car ? 0.f : std::fmax(-0.35f, std::fmin(0.35f, turnedBy * (tune.hipSway - 1)));
        Q dir = norm(mul(Q{0, 0, std::sin(more / 2), std::cos(more / 2)}, calm));   // where the tail wants to point
        // On a bicycle the hips rock with every stroke. A tail this long would wag with them, so it keeps to where they point on average.
        if (!live || in.dt > 0.3f || !in.car || in.limp) ride = dir;
        else {
            if (ride.x * dir.x + ride.y * dir.y + ride.z * dir.z + ride.w * dir.w < 0) ride = {-ride.x, -ride.y, -ride.z, -ride.w};
            const float by = -std::fmax(-0.6f, std::fmin(0.6f, in.turn)) / 2;   // the body turned under it
            ride = mul(Q{0, 0, std::sin(by), std::cos(by)}, ride);
            const float k = 1 - std::exp(-in.dt / kRideCalm);
            ride = norm(Q{ride.x + (dir.x - ride.x) * k, ride.y + (dir.y - ride.y) * k, ride.z + (dir.z - ride.z) * k, ride.w + (dir.w - ride.w) * k});
            const Q off = mul(ride, conj(dir));
            if (const float half = std::acos(std::fmin(1.f, std::fabs(off.w))); half > kRideMost / 2) {
                const float m = std::sin(kRideMost / 2) / std::sin(half) * (off.w < 0 ? -1.f : 1.f);
                ride = norm(mul(Q{off.x * m, off.y * m, off.z * m, std::cos(kRideMost / 2)}, dir));
            }
            dir = ride;
        }
        const float amount = in.limp ? 0.f : wet ? kSwayWet + 0.7f * std::fmin(in.pace, 2.5f) : in.car ? 0.3f : 1.f / (1 + 0.6f * std::fmin(in.pace, 6.f));   // less in a walk or run: the hips move it there
        sway += (amount - sway) * (1 - std::exp(-in.dt / 0.5f));
        phase += in.dt * 6.2831853f * (0.33f + 0.09f * std::fmin(in.pace, 6.f));
        drift += in.dt * 0.7f;
        if (phase > 6.2831853f) phase -= 6.2831853f;
        if (drift > 6.2831853f) drift -= 6.2831853f;
        if (!live || in.dt > 0.3f) line = trail;
        else {
            if (line.x * trail.x + line.y * trail.y + line.z * trail.z + line.w * trail.w < 0) line = {-line.x, -line.y, -line.z, -line.w};
            const float k = 1 - std::exp(-in.dt / 0.35f);
            line = norm(Q{line.x + (trail.x - line.x) * k, line.y + (trail.y - line.y) * k, line.z + (trail.z - line.z) * k, line.w + (trail.w - line.w) * k});
        }
        // into the water and out of it takes half a second
        soak += ((wet ? 1.f : 0.f) - soak) * (1 - std::exp(-in.dt / 0.5f));
        if (!live || in.dt > 0.3f) soak = wet ? 1.f : 0.f;
        goal[0] = in.hips.t + rot(real, s.joint[0].t);   // the root stays on the body
        for (int i = 1; i <= N; ++i) goal[i] = goal[0] + rot(wet ? line : dir, (i < N ? s.joint[i].t : s.tip) - s.joint[0].t);
        for (const V& g : goal) if (!ok(g)) return reset(), false;
        if (live && (in.dt > 0.3f || len(goal[0] - p[0]) > 0.6f)) live = false;   // the game stood still, or the body was put elsewhere
        if (!live) {
            for (int i = 0; i <= N; ++i) p[i] = goal[i], v[i] = {0, 0, 0};
            live = true;
        }
        const float dt = std::fmin(in.dt, 1.f / 12);
        const int steps = dt > 0.0005f ? int(std::ceil(dt / kStep)) : 0;
        {
            const V now = in.car && in.open && !in.limp ? in.speed * (kRideWind * tune.wind / (1 + len(in.speed) / kRideFull)) : V{0, 0, 0};
            gale = !blown ? now : gale + (now - gale) * (1 - std::exp(-in.dt / kGale)), blown = true;
            gust += in.dt * 6.2831853f * (0.8f + 0.25f * len(gale));
            if (gust > 62.831853f) gust -= 62.831853f;
        }
        const float blow = in.car ? len(gale) : 0.f, flutter = std::fmax(0.f, std::fmin(1.f, blow - 0.8f));
        const V aside = cross(V{0, 0, 1}, gale);
        if (steps) {
            const float h = dt / float(steps), share = in.car ? kPushCar : airy ? kFloatPush : kPush;
            // the weight counts only as far as the hips are tilted: the model's rest shape already hangs
            const Q lean = mul(calm, conj(upright));
            const V weight = (down - rot(lean, down)) * (in.limp ? 1.f : 0.5f * (1 - soak) * light);
            const float a = std::fmax(-0.6f, std::fmin(0.6f, in.turn)) * (in.car && !in.limp ? 1.f : in.car ? kPushCar : kTurn) / float(steps), ca = std::cos(-a), sa = std::sin(-a);
            V kick = in.speedUp * (-share / float(steps));
            const float most = 1.6f / float(steps), k0 = len(kick);
            if (k0 > most) kick = kick * (most / k0);
            const V from = p[0], way = goal[0] - from, past = airy && !in.car ? in.speed * (kFloatDrag * (1 - soak)) : V{0, 0, 0};
            V air[N + 1]{};
            for (int i = 1; i <= N; ++i) {   // a wave that runs down to the tip
                const float at = gust - 0.9f * float(i);
                air[i] = in.car ? gale * (1 + 0.15f * flutter * std::sin(at)) + aside * (0.045f * flutter * std::sin(0.7f * at + 1)) : past;
            }
            for (int n = 1; n <= steps; ++n) {
                p[0] = from + way * (float(n) / float(steps));
                Q frame = dir;
                const float light_ = 1 - 0.8f * std::fmin(1.f, blow / 1.5f);   // in the wind it is held less to its place
                for (int i = 1; i <= N; ++i) {
                    const float bendMost = airy ? (i == 1 ? kFloatRoot : kFloatRest) * std::fmin(1.f, bendAll / kBend) : bendAll;
                    const V r = restPiece(s, i);
                    // its own swaying: each joint bends a little later than the one before, never quite the same twice
                    const float bend = kSway * swayBy * sway * (0.75f + 0.25f * std::sin(drift)) * std::sin(phase - 0.75f * float(i));
                    const V angle = rot(Q{0, 0, std::sin(bend / 2), std::cos(bend / 2)}, rot(frame, r));
                    const V straight = p[0] + (goal[i] - goal[0]) - p[i - 1];
                    const float up0 = in.limp ? kHoldLimp : airy && !in.car ? kFloatHold : kHold * light_, side0 = airy && !in.car ? kFloatHold : in.limp || !in.car ? kSideHold : kHold * light_;
                    const float up = up0 + (kHoldWet - up0) * soak, side = side0 + (kHoldWet - side0) * soak;
                    V aim{angle.x + (straight.x - angle.x) * side, angle.y + (straight.y - angle.y) * side, angle.z + (straight.z - angle.z) * up};
                    aim = aim * (len(r) / std::fmax(len(aim), 1e-5f));
                    const V want = p[i - 1] + aim;
                    const float firm = kFirst + (kLast - kFirst) * float(i - 1) / float(N - 1);
                    const float long_ = len(r), w0 = tune.stiff * quick * (airy && !in.car ? firm + (kFloatTail.spring - firm) * (1 - soak) : firm), w = in.limp ? w0 * kFall : w0;
                    V q = p[i], u = v[i];
                    q = {ca * q.x - sa * q.y, sa * q.x + ca * q.y, q.z};
                    const float ws = w * softSide * ((in.car ? 1.f : sideShare) * (1 - soak) + wetShare * soak), wu = w * softUp * (1 - soak + wetShare * soak), ks = ws * ws * h, ku = wu * wu * h, ds = std::exp(-2 * tune.settle * ((in.car ? kRideDamp : airy ? drag : kSideDamp) * (1 - soak) + kDampWet * soak) * ws * brakeSide * h),
                                du = std::exp(-2 * tune.settle * ((in.car && !in.limp ? kRideDamp : airy ? drag : kDamp) * (1 - soak) + kDampWet * soak) * wu * brakeUp * h);
                    u = u + kick + weight * h + V{(want.x - q.x) * ks, (want.y - q.y) * ks, (want.z - q.z) * ku};
                    u = {(u.x + air[i].x) * ds - air[i].x, (u.y + air[i].y) * ds - air[i].y, (u.z + air[i].z) * du - air[i].z};
                    V nq = q + u * h;
                    if (!in.limp && !wet && want.z > s.ground + 0.05f) nq.z = std::fmax(nq.z, s.ground);
                    // no further than the joint bends, and the piece keeps its length
                    V d = nq - p[i - 1];
                    const V dw = want - p[i - 1];
                    const float ld = len(d);
                    if (ld < 1e-5f) d = dw;
                    const float c = dot(d, dw) / (std::fmax(ld, 1e-5f) * long_);
                    const bool atLimit = c < std::cos(bendMost);
                    if (atLimit) {
                        const Q full = arc(dw, d);
                        const float half = std::acos(std::fmin(1.f, std::fabs(full.w))), sh = std::sin(half);
                        if (sh > 1e-5f) {
                            const float k = std::sin(bendMost / 2) / sh;
                            d = rot(Q{full.x * k, full.y * k, full.z * k, std::cos(bendMost / 2)}, dw);
                        } else d = dw;
                    }
                    d = d * (long_ / std::fmax(len(d), 1e-5f));
                    nq = p[i - 1] + d;
                    v[i] = (nq - q) * (1 / h);
                    if (atLimit) v[i] = v[i] + (u - v[i]) * (0.2f * std::fmin(1.f, free_));   // loose, it takes less of the pull along
                    const float sp = len(v[i]);
                    if (sp > 12) v[i] = v[i] * (12 / sp);
                    p[i] = nq;
                    frame = norm(mul(arc(rot(frame, r), d), frame));
                }
            }
        }
        for (int i = 0; i <= N; ++i) if (!ok(p[i]) || !ok(v[i])) return reset(), false;
        // the pieces' turns, from the places; between steps the first joint may have moved a little
        const V shift = goal[0] - p[0];
        Q frame = dir;
        for (int i = 0; i < N; ++i) {
            const V r = restPiece(s, i + 1);
            frame = norm(mul(arc(rot(frame, r), p[i + 1] - p[i]), frame));
            out[i] = {norm(mul(frame, s.joint[i].q)), p[i] + shift};
        }
        return true;
    }

    Q upright{0, 0, 0, 1};           // the hips' turn at rest
    Q line{0, 0, 0, 1};              // in water: the line behind the body
    Q yawOnly{0, 0, 0, 1};           // in water: which way round the body is
    float soak = 0;                  // 0 dry, 1 swimming
    Q calm{0, 0, 0, 1};              // the hips' turn as the tail takes it
    Q ride{0, 0, 0, 1};              // on a bike: where the hips point on average
    V gale{0, 0, 0};                 // the ride's wind, evened out
    float gust = 0;                  // where its fluttering is
    bool blown = false;
    float yawNow = 0;                // how far the pose turns the hips from their rest direction, radians
    float yawMean = 0, phase = 0, drift = 0, sway = 0;
    float yawWas = 0, spin = 0, slack = 0;   // how fast it all turns, and how loose that has made the tail (0 to 1)

private:
    static V restPiece(const Shape& s, int i) { return (i < N ? s.joint[i].t : s.tip) - s.joint[i - 1].t; }
};

// A strongly curved tail on six bones keeps the curve inside each piece when it streams out straight: ripples. A model may have six more bones,
// one in the middle of each piece. The springs still move six pieces; the half pieces turn by what lies between them, so the bends are spread out.
struct Halves {
    bool there;
    Place joint[N];                  // against the hips, at rest
};
// OUT: the six joints as step() made them; ALL gets the smooth line: first the six joints, then the six in between.
inline void smooth(const Shape& s, const Halves& half, const Place* out, Place* all) {
    Q turn[N];
    for (int i = 0; i < N; ++i) turn[i] = norm(mul(out[i].q, conj(s.joint[i].q)));
    auto between = [](Q a, Q b, float k) {
        const float side = a.x * b.x + a.y * b.y + a.z * b.z + a.w * b.w < 0 ? -1.f : 1.f;
        return norm(Q{a.x + (b.x * side - a.x) * k, a.y + (b.y * side - a.y) * k, a.z + (b.z * side - a.z) * k, a.w + (b.w * side - a.w) * k});
    };
    // How much of its rest curve is left at each piece's ends (1: all, 0: stretched out)? The curve inside the piece goes with it.
    V rest[N], way[N];
    for (int i = 0; i < N; ++i) {
        const V r = (i + 1 < N ? s.joint[i + 1].t : s.tip) - s.joint[i].t;
        rest[i] = r * (1 / std::fmax(len(r), 1e-5f)), way[i] = rot(turn[i], rest[i]);
    }
    float left[N];
    for (int i = 0; i < N; ++i) {
        float now = 0, was = 0;
        for (int e = i; e <= i + 1; ++e) {
            if (e < 1 || e >= N) continue;
            const V a = cross(rest[e - 1], rest[e]), b = rot(conj(turn[i]), cross(way[e - 1], way[e]));
            now += dot(a, b), was += dot(a, a);
        }
        left[i] = was < 1e-3f ? 1.f : std::fmax(0.f, std::fmin(1.f, now / was));
    }
    // LINE: where a half piece would point if the tail were a smooth line through the six pieces.
    auto straighten = [&](Q by, V half_, V line, float keep) {
        const Q in = arc(line, half_);
        return norm(mul(by, mul(between(Q{0, 0, 0, 1}, in, keep), conj(in))));
    };
    auto mean = [](V a, V b) { return a * 0.75f + b * 0.25f; };
    V at = out[0].t;
    for (int i = 0; i < N; ++i) {
        Q first = i ? between(turn[i], turn[i - 1], 0.25f) : turn[0], second = i + 1 < N ? between(turn[i], turn[i + 1], 0.25f) : turn[i];
        first = straighten(first, half.joint[i].t - s.joint[i].t, i ? mean(rest[i], rest[i - 1]) : rest[i], left[i]);
        second = straighten(second, (i + 1 < N ? s.joint[i + 1].t : s.tip) - half.joint[i].t, i + 1 < N ? mean(rest[i], rest[i + 1]) : rest[i], left[i]);
        all[i] = {norm(mul(first, s.joint[i].q)), at};
        at = at + rot(first, half.joint[i].t - s.joint[i].t);
        all[N + i] = {norm(mul(second, half.joint[i].q)), at};
        if (i + 1 < N) at = at + rot(second, s.joint[i + 1].t - half.joint[i].t);
    }
}

// Six bones set along a tail: pieces of 5 to 60 cm, the first at the hips, the last well away from them.
// SAID: the character's own file says that this is one, so it may be short.
inline bool looksLikeTail(const Shape& s, bool said = false) {
    if (len(s.joint[0].t) > (said ? 0.6f : 0.35f) || len(s.joint[N - 1].t) < (said ? 0.15f : 0.7f)) return false;
    for (int i = 1; i < N; ++i) {
        const float l = len(s.joint[i].t - s.joint[i - 1].t);
        if (!(l > (said ? 0.03f : 0.05f) && l < 0.6f)) return false;
    }
    return true;
}

}  // namespace tail
