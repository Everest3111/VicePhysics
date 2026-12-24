// The numbers of a character somebody brought: mods\VicePhysics\jason.txt and lucia.txt, written by the importer or by hand. They say
// where the tail, ears and hair are, so nothing has to be built again for another character. A line it doesn't know is passed over.
//   tail  x y z (first joint)  x y z (last joint)  ahead up      against SKEL_Pelvis; ahead and up: where the hidden tail goes, from its first joint
//   part  ear|mane|side|lock  joints  tags  x y z (each joint)  x y z (tip)  down side      against SKEL_Head
// Lengths in metres: x to the character's left, y backwards, z up. Tags are hexadecimal.
#pragma once
#include "hairshape.h"
#include <cstdio>
#include <cstdlib>
#include <cstring>
namespace character {
struct Own {
    hair::Table part[8]{};
    int parts = 0;
    bool tail = false;
    tail::V first{}, last{};
    float ahead = 0, up = 0;
    int bad = 0;              // lines that made no sense
};
// TEXT is cut into words. Everything outside sensible limits is refused: the numbers go into the game's skeleton.
inline Own read(char* text) {
    Own out;
    for (char* line = text; line && *line;) {
        char* next = strpbrk(line, "\r\n");
        if (next) *next++ = 0;
        char* rest = nullptr;
        char* word = strtok_s(line, " \t", &rest);
        line = next;
        if (!word || *word == '#') continue;
        auto number = [&](float& v, float most) {
            const char* w = strtok_s(nullptr, " \t", &rest);
            char* end = nullptr;
            if (!w) return false;
            v = strtof(w, &end);
            return end != w && !*end && v >= -most && v <= most;
        };
        auto place = [&](tail::V& v, float most) { return number(v.x, most) && number(v.y, most) && number(v.z, most); };
        if (!strcmp(word, "tail")) {
            tail::V a, b;
            float ahead, up;
            if (place(a, 0.6f) && place(b, 4) && number(ahead, 0.6f) && number(up, 0.6f)) out.tail = true, out.first = a, out.last = b, out.ahead = ahead, out.up = up;
            else ++out.bad;
        } else if (!strcmp(word, "part")) {
            hair::Table t{};
            const char* kind = strtok_s(nullptr, " \t", &rest);
            float n = 0;
            bool good = kind && number(n, 2) && (n == 1 || n == 2) && out.parts < 8;
            t.n = int(n);
            if (good && !strcmp(kind, "ear")) t.name = "ear", t.kind = hair::kEar;
            else if (good && !strcmp(kind, "mane")) t.name = "mane", t.kind = hair::kMane;
            else if (good && !strcmp(kind, "side")) t.name = "side hair", t.kind = hair::kSide;
            else if (good && !strcmp(kind, "lock")) t.name = "front hair", t.kind = hair::kLock;
            else good = false;
            for (int i = 0; good && i < t.n; ++i) {
                const char* w = strtok_s(nullptr, " \t", &rest);
                char* end = nullptr;
                const long v = w ? strtol(w, &end, 16) : 0;
                good = w && end != w && !*end && v > 0 && v < 0x10000;
                t.tag[i] = int(v);
            }
            for (int i = 0; good && i < t.n; ++i) good = place(t.place[i], 2);
            good = good && place(t.tip, 2) && number(t.down, 90) && number(t.side, 90) && t.down >= 0 && t.side >= 0;
            for (int i = 0; good && i < t.n; ++i) good = tail::len((i + 1 < t.n ? t.place[i + 1] : t.tip) - t.place[i]) > 0.015f;   // no piece without a length
            if (good) out.part[out.parts++] = t;
            else ++out.bad;
        }
    }
    return out;
}
}  // namespace character
