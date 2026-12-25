// Expressions. The game can't use an avatar's own face shapes either: the model has its brows, cheeks, mouth and lids on ten spare head bones
// that only slide, all of them resting at one place between the eyes. Every shape is a way for each bone, a mood is a sum of shapes, and
// blinking and looking about (eyes.h) go on top.
#pragma once
#include "tail.h"
namespace mood {
using tail::V;
enum { kBones = 10 };
enum Shape { kBrowDown, kBrowInner, kBrowOuter, kSmile, kFrown, kCheeks, kNose, kWide, kShut, kLookUp, kLookDown, kLookLeft, kLookRight, kShapes, kMixed = kLookUp };
// The bones' tags, their common place from SKEL_Head, and the ways.
struct Table { int tag[kBones]; V place; V way[kBones][kShapes]; };
// Newer models have the right half of the face on ten bones of its own, in the same order and at the same place: one eye can close alone.
constexpr int kRightTag[kBones] = {0xECFB, 0xEC21, 0x9F1A, 0xE28C, 0xF0F6, 0x5239, 0x339B, 0x8E1D, 0x14CB, 0x6232};
// Four of the bones carry one of the others: those come first when the places are written.
constexpr int kOrder[kBones] = {6, 7, 8, 9, 0, 1, 2, 3, 4, 5};

// The first seven are in the menu, the others only come from the game's own moods (gamemood.h). kOther: a mood of the game nobody has placed.
enum Mood { kNeutral, kHappy, kSmug, kAngry, kSad, kSurprised, kHurt, kPicks, kContent = kPicks, kExcited, kFurious, kKiss, kScared, kDisgust, kFocus, kDrunk, kTired, kAsleep, kMoods, kOther = 255 };
constexpr const char* kName[kMoods] = {"Neutral", "Happy", "Smug", "Angry", "Sad", "Surprised", "Hurt", "Content", "Excited", "Furious", "Kissing", "Scared", "Disgusted", "Focused", "Drunk", "Tired", "Asleep"};
//                                   brows: down, inner, outer up | smile frown cheeks nose | eyes wide, shut
constexpr float kMix[kMoods][kMixed] = {{0, 0, 0, 0, 0, 0, 0, 0, 0},
                                        {0, 0, 0, 1, 0, 1, 0, 0, .25f},
                                        {.5f, 0, 0, .6f, 0, 0, 0, 0, .35f},
                                        {1, 0, 0, 0, .5f, 0, .7f, 0, 0},
                                        {0, 1, 0, 0, .8f, 0, 0, 0, .3f},
                                        {0, .5f, .8f, 0, 0, 0, 0, 1, 0},
                                        {.4f, .5f, 0, 0, .7f, 1, .8f, 0, .45f},
                                        {0, 0, .2f, .45f, 0, .3f, 0, 0, .05f},     // content
                                        {0, .3f, .6f, 1, 0, .6f, 0, .4f, 0},       // excited
                                        {1.2f, 0, 0, 0, .8f, .3f, 1.1f, 0, .1f},   // furious
                                        {0, .3f, .5f, 0, .3f, 0, 0, 0, .3f},       // kissing
                                        {0, 1, .3f, 0, .7f, 0, 0, .7f, 0},         // scared
                                        {.7f, 0, 0, 0, .8f, .8f, 1, 0, .25f},      // disgusted
                                        {.65f, 0, 0, 0, .15f, .5f, .2f, 0, .15f},  // focused
                                        {0, .3f, 0, .3f, 0, 0, 0, 0, .5f},         // drunk
                                        {0, .4f, 0, 0, .3f, 0, 0, 0, .45f},        // tired
                                        {0, 0, 0, 0, 0, 0, 0, 0, 1}};              // asleep

struct Face {
    float now[kMixed]{};
    // Goes from one mood to the next in about a third of a second.
    void step(float dt, int mood, float strength, float speed) {
        dt = std::fmax(0.f, std::fmin(dt, 0.25f));
        const float part = 1 - std::exp(-dt * speed / 0.13f);
        for (int i = 0; i < kMixed; ++i) {
            const float to = std::fmin(i == kShut ? (mood == kAsleep ? 1.f : 0.8f) : 1.4f, kMix[mood >= 0 && mood < kMoods ? mood : 0][i] * strength);
            now[i] += (to - now[i]) * part;
            if (std::fabs(to - now[i]) < 1e-4f) now[i] = to;
        }
    }
    // LIDS: how far they are shut in all, the mood's own share included; AX, AY: how far they go along with the look, left and up positive.
    void ways(const Table& t, float lids, float ax, float ay, V* off) const {
        float a[kShapes];
        for (int i = 0; i < kMixed; ++i) a[i] = now[i];
        a[kBrowInner] *= 1 - 0.5f * lids, a[kBrowOuter] *= 1 - 0.5f * lids, a[kWide] *= 1 - lids;   // raised brows would hold the lids open
        a[kShut] = lids * 1.04f;
        a[kLookUp] = std::fmax(0.f, ay), a[kLookDown] = std::fmax(0.f, -ay), a[kLookLeft] = std::fmax(0.f, ax), a[kLookRight] = std::fmax(0.f, -ax);
        for (int b = 0; b < kBones; ++b) {
            off[b] = {};
            for (int i = 0; i < kShapes; ++i) if (a[i] != 0) off[b] = off[b] + t.way[b][i] * a[i];
        }
    }
};
}  // namespace mood
#include "moodtable.h"
#include "gamemood.h"
namespace mood {
inline int find(const Known* t, int n, uint32_t name) {   // the look, or -1
    int a = 0, b = n;
    while (a < b) { const int m = (a + b) / 2; if (t[m].name < name) a = m + 1; else b = m; }
    return a < n && t[a].name == name ? t[a].look : -1;
}
template <int N> int look(const Known (&t)[N], uint32_t name) { return name ? find(t, N, name) : -1; }
inline bool dict(uint32_t name) { for (const uint32_t d : kGameDict) if (d == name) return true; return false; }
}  // namespace mood
