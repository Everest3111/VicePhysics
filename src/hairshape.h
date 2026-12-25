// Where the ears, the mane and the hair of the two models are: metres from SKEL_Head's rest place, in the skeleton file's axes
// (x sideways, y backwards, z up). They come from the built models; a body whose bones rest elsewhere is left alone.
#pragma once
#include "tail.h"
namespace hair {
enum Kind { kEar, kMane, kSide, kLock };
struct Table {
    const char* name;
    Kind kind;
    int n;                  // joints, 1 or 2
    int tag[2];
    tail::V place[2], tip;
    float down, side;       // how far the whole chain may swing down, and towards its own side, before it goes into the body (degrees, tried out on the models)
};
constexpr int kChains = 6;
// The models' own numbers, read from the built files.
constexpr bool kReal = true;
constexpr Table kTable[2][kChains] = {
    {{"left ear", kEar, 2, {0xBCA3, 0xC068}, {{0.072f, -0.006f, 0.187f}, {0.105f, -0.046f, 0.294f}}, {0.131f, -0.084f, 0.489f}, 45, 45},
     {"right ear", kEar, 2, {0xBCC9, 0x1C5B}, {{-0.072f, -0.006f, 0.187f}, {-0.105f, -0.046f, 0.294f}}, {-0.131f, -0.084f, 0.489f}, 45, 45},
     {"mane", kMane, 2, {0x3F59, 0x1182}, {{0, 0.133f, 0.113f}, {0, 0.278f, 0.097f}}, {0, 0.424f, 0.081f}, 27, 45},
     {"left side", kSide, 1, {0x9EE1, 0}, {{0.056f, 0.097f, 0.092f}, {}}, {0.252f, 0.264f, 0.002f}, 39, 45},
     {"right side", kSide, 1, {0x4052, 0}, {{-0.056f, 0.097f, 0.092f}, {}}, {-0.252f, 0.264f, 0.002f}, 39, 45},
     {"", kLock, 0, {0, 0}, {{}, {}}, {}, 0, 0}},
    {{"left ear", kEar, 2, {0xBCA3, 0xC068}, {{0.067f, -0.006f, 0.175f}, {0.099f, -0.043f, 0.276f}}, {0.123f, -0.079f, 0.459f}, 45, 45},
     {"right ear", kEar, 2, {0xBCC9, 0x1C5B}, {{-0.067f, -0.006f, 0.175f}, {-0.099f, -0.043f, 0.276f}}, {-0.123f, -0.079f, 0.459f}, 45, 45},
     {"back hair", kMane, 2, {0x3F59, 0x1182}, {{-0.011f, 0.074f, 0.087f}, {0.004f, 0.117f, 0.076f}}, {0.019f, 0.160f, 0.065f}, 9, 36},
     {"left hair", kSide, 1, {0x9EE1, 0}, {{0.007f, 0.062f, 0.108f}, {}}, {0.147f, 0.143f, 0.079f}, 18, 12},
     {"right hair", kSide, 1, {0x4052, 0}, {{-0.036f, 0.073f, 0.114f}, {}}, {-0.179f, 0.176f, 0.083f}, 33, 24},
     {"front lock", kLock, 2, {0x5766, 0x7CE0}, {{-0.020f, -0.017f, 0.153f}, {0.031f, -0.107f, 0.148f}}, {0.082f, -0.197f, 0.142f}, 33, 45}}};
}  // namespace hair
