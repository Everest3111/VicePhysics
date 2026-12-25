// A hand that comes to the game's mouth goes on to the avatar's, which sits further out: the whole arm is bent to it (two pieces, elbow
// kept on its side), the hand keeps its turn and what it holds. Worked out in the skeleton's object space right after the game's pose.
#pragma once
#include "tail.h"
namespace arm {
using namespace tail;

constexpr V kLips{0, -0.099f, -0.020f};              // the game's lips against SKEL_Head at rest, in the skeleton file's axes (x sideways, y backwards, z up)
constexpr float kNear = 0.26f, kFar = 0.40f;         // the wrist's distance from them: closer than the first the whole way is added, further than the second nothing
constexpr float kEase = 0.25f;                       // seconds to let go when the hand is needed for something else

inline float smooth(float x) { x = std::fmax(0.f, std::fmin(1.f, x)); return x * x * (3 - 2 * x); }
// WRIST against the head, in the same axes. A hand behind the face isn't eating.
inline float share(V wrist) { return smooth((kFar - len(wrist - kLips)) / (kFar - kNear)) * smooth((-wrist.y + 0.02f) / 0.06f); }

struct Bend { Q upper, lower; V elbow, hand; };      // turns about the shoulder and the old elbow, and the new places
// Shoulder, elbow and hand now, and the way the hand should go. False: the arm is stretched or folded so far that it can't be told.
inline bool reach(V shoulder, V elbow, V hand, V by, Bend& out) {
    const V a = elbow - shoulder, b = hand - elbow, was = hand - shoulder;
    const float la = len(a), lb = len(b), lw = len(was);
    if (la < 0.05f || lb < 0.05f || lw < 0.05f) return false;
    V to = was + by;
    const float lt = len(to), d = std::fmax(std::fabs(la - lb) + 0.02f, std::fmin((la + lb) * 0.995f, lt));
    if (lt < 0.05f) return false;
    to = to * (1 / lt);
    const V n = was * (1 / lw), off = a - n * dot(a, n);
    if (len(off) < 0.005f) return false;
    V pole = rot(arc(n, to), off);
    pole = pole - to * dot(pole, to);
    pole = pole * (1 / std::fmax(len(pole), 1e-5f));
    const float along = (la * la - lb * lb + d * d) / (2 * d), high = std::sqrt(std::fmax(0.f, la * la - along * along));
    out.hand = shoulder + to * d, out.elbow = shoulder + to * along + pole * high;
    out.upper = arc(a, out.elbow - shoulder), out.lower = arc(b, out.hand - out.elbow);
    return ok(out.hand) && ok(out.elbow);
}
}  // namespace arm
