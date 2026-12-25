// Blinking and looking about. The game can't use an avatar's own eye shapes, so the model has its eyelids on three spare head bones, which
// slide: one takes the lids down, one takes them up, one lets them go along with the look. Each eyeball is on a bone of its own and turns.
#pragma once
#include "tail.h"
namespace eyes {
using tail::V;
enum { kBones = 5 };           // lids down, lids up, lids along, left eyeball, right eyeball
// Metres, axes of the skeleton file: x left, y back, z up. PLACE: each bone's, from SKEL_Head. A tag of 0: this model does without that bone.
// DOWN and UP: how far the lids' bones go to shut them; LEFT to DOWNWARD: how far the third one goes with a normal wide look.
struct Table { int tag[kBones]; V place[kBones]; V down, up, left, right, upward, downward; };
constexpr Table kTable[2] = {
    {{0xF3C2, 0xEA62, 0x04BA, 0xEC39, 0x77AA}, {{0, -0.0989f, 0.0955f}, {0, -0.0989f, 0.0955f}, {0, -0.0989f, 0.0955f}, {0.0346f, -0.0721f, 0.0983f}, {-0.0346f, -0.0721f, 0.0983f}},
     {0, 0.0039f, -0.0396f}, {0, -0.0099f, 0.0417f}, {0.0165f, 0, 0.0003f}, {-0.0164f, 0, 0.0003f}, {0, -0.0005f, 0.0226f}, {0, 0.0008f, -0.0286f}},
    {{0xF3C2, 0xEA62, 0x04BA, 0xEC39, 0x77AA}, {{0, -0.0914f, 0.0898f}, {0, -0.0914f, 0.0898f}, {0, -0.0914f, 0.0898f}, {0.0325f, -0.0676f, 0.0921f}, {-0.0325f, -0.0676f, 0.0921f}},
     {0, 0.0037f, -0.0371f}, {0, -0.0093f, 0.0391f}, {0.0154f, 0, 0.0003f}, {-0.0154f, 0, 0.0003f}, {0, -0.0005f, 0.0212f}, {0, 0.0008f, -0.0268f}}};

constexpr float kSide = 18 / 57.29578f, kHigh = 12 / 57.29578f;   // the normal limits; from about 25 and 17 degrees on the pupil goes under the lid
enum Hold { kFree, kLeft, kRight, kUp, kDown, kShut };            // held from the menu, to try the limits out

struct Input {
    float dt;
    float turn;              // how far the body turned since the last picture, radians, left positive
    bool shut;               // knocked down or asleep: closed until it is over
    float blinks, quick;     // how often and how fast it blinks, shares of the normal
    float side, high;        // how far an eyeball turns at most, radians
    float speed, often;      // how fast it goes there, how often it looks at something else
    float turns, along;      // how much into turns; how much of the avatar's own lid shapes goes with a normal wide look
    float droop;             // how far the lids hang, 0 to 1
    int hold;
    bool given = false;      // the game says where to look: GIVENX left and GIVENY up, radians against the head
    float givenX = 0, givenY = 0;
    bool ruled = false;      // the game says where the lids are: no blinks of our own
    float lid[2] = {0, 0};   // how far it has them shut, left and right, 0 to 1
    bool apart = false;      // the model has lids of their own for each eye; else both go with the further one
    float mood = 0;          // how far the mood has them shut: the further of the two counts
};
inline float ease(float x) { return x * x * (3 - 2 * x); }

struct Eyes {
    enum Lids { kOpen, kClosing, kClosed, kOpening };
    Lids lids = kOpen;
    float shut = 0, held = 0, next = 1.5f, stay = 1, fast = 0;   // shut: 0 to 1, before easing
    float x = 0, y = 0, toX = 0, toY = 0;                        // where they look: left and up are positive, 1 is as far as the settings let them
    bool again = false, wasShut = false;
    int blinked = 0;
    float lidNow[2] = {0, 0};      // the game's share, kept a moment when it is gone
    float closed[2] = {0, 0};      // how far each eye is shut in all, left and right
    float closedNow = 0, alongX = 0, alongY = 0;   // what step made of it: how far the lids are shut in all, how far they go along with the look
    uint32_t dice = 0x9E3779B9u;

    float roll() { dice ^= dice << 13, dice ^= dice >> 17, dice ^= dice << 5; return float(dice % 10000) / 10000; }
    void blink() { if (lids == kOpen) lids = kClosing, ++blinked; }

    // OFF gets the way of each of the lids' three bones, BALL the turn of both eyeballs, in the skeleton file's axes.
    void step(const Table& t, const Input& in, V* off, tail::Q& ball) {
        const float dt = std::fmax(0.f, std::fmin(in.dt, 0.25f));
        // The lids: shut in a tenth of a second, up again a little slower. However slow the pictures come, one of them shows them closed.
        const bool free = in.hold == kFree;
        const float blinks = in.ruled ? 0.f : in.blinks;
        for (int k = 0; k < 2; ++k) {
            const float lid = in.apart ? in.lid[k] : std::fmax(in.lid[0], in.lid[1]);
            lidNow[k] = in.ruled && free ? std::fmax(0.f, std::fmin(1.f, lid)) : std::fmax(0.f, lidNow[k] - dt * 8);
        }
        if (in.shut || in.hold == kShut) {
            shut = std::fmin(1.f, shut + dt / 0.25f), lids = kClosed, held = 0, wasShut = true;
        } else {
            if (wasShut) wasShut = false, again = true;   // blinks itself awake
            if (lids == kOpen && blinks > 0 && free) {
                next -= dt * blinks;
                if (next <= 0) blink(), next = 2.2f + 4.6f * roll(), again = roll() < 0.15f;
            }
            if (lids == kClosing) {
                shut += dt * in.quick / 0.09f;
                if (shut >= 1) shut = 1, lids = kClosed, held = 0;
            } else if (lids == kClosed) {
                held += dt;
                if (held * in.quick >= 0.05f) lids = kOpening;
            } else if (lids == kOpening) {
                shut -= dt * in.quick / 0.16f;
                if (shut <= 0) {
                    shut = 0, lids = kOpen;
                    if (again) again = false, next = blinks > 0 ? std::fmin(next, 0.12f * blinks) : next;
                }
            }
        }
        // Looking: rests on something for a while, then jumps to the next place, mostly near the middle and more sideways than up and down.
        stay -= dt * in.often;
        if (in.often <= 0) toX = toY = 0;
        if (stay <= 0) {
            const float wide = roll() < 0.45f ? 0.3f : 1.f, wasX = toX;
            toX = (2 * roll() - 1) * wide, toY = (2 * roll() - 1) * wide * 0.7f, stay = 0.5f + 2.6f * roll();
            if (blinks > 0 && free && std::fabs(toX - wasX) > 0.9f && roll() < 0.4f) blink();   // a wide look often comes with a blink
        }
        const float rate = dt > 0.001f ? std::fmax(-4.f, std::fmin(4.f, in.turn / dt)) : 0.f;
        fast += (rate - fast) * std::fmin(1.f, dt / 0.12f);
        float wantX = std::fmax(-1.f, std::fmin(1.f, toX + fast * 0.45f * in.turns)), wantY = toY;
        // Following the game: its direction, and the own darts much smaller on top.
        if (in.given) wantX = std::fmax(-1.f, std::fmin(1.f, in.givenX / std::fmax(in.side, 0.01f) + toX * 0.15f)), wantY = std::fmax(-1.f, std::fmin(1.f, in.givenY / std::fmax(in.high, 0.01f) + toY * 0.15f));
        if (!free) wantX = in.hold == kLeft ? 1.f : in.hold == kRight ? -1.f : 0.f, wantY = in.hold == kUp ? 1.f : in.hold == kDown ? -1.f : 0.f;
        const float most = dt * 14 * in.speed;
        const float dx = wantX - x, dy = wantY - y, way = std::sqrt(dx * dx + dy * dy), part = way > most ? most / way : 1.f;
        x += dx * part, y += dy * part;
        const float hang = std::fmax(0.f, std::fmin(1.f, in.droop)), mood = std::fmax(0.f, std::fmin(1.f, in.mood));
        for (int k = 0; k < 2; ++k) closed[k] = 1 - (1 - hang) * (1 - std::fmax(lidNow[k], mood)) * (1 - ease(shut));
        const float most_ = std::fmax(closed[0], closed[1]), least = std::fmin(closed[0], closed[1]);
        off[0] = t.down * most_, off[1] = t.up * most_;
        // Behind closing lids the eyes swing back to the middle: turned far they would show through.
        const float open = 1 - least * least, sx = x * open * in.side, sy = y * open * in.high, ax = sx / kSide * in.along, ay = sy / kHigh * in.along;
        closedNow = most_, alongX = ax, alongY = ay;
        off[2] = (ax >= 0 ? t.left * ax : t.right * -ax) + (ay >= 0 ? t.upward * ay : t.downward * -ay);
        const float a = sx / 2, b = -sy / 2;
        ball = tail::norm(tail::mul(tail::Q{std::sin(b), 0, 0, std::cos(b)}, tail::Q{0, 0, std::sin(a), std::cos(a)}));
    }
};
}  // namespace eyes
