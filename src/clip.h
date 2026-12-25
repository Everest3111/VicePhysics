// The game's own eyelids. The game leaves them out of the frame of a body whose head has no face of the game's make, but the clips its faces
// play have them. A character's face has a player with ten layers (the mood's four, short expressions, talking, scenes); each says which clip
// it plays and since when. This reads the two lids' curves out of those clips, only reads, and works out where the lids are now.
#pragma once
#include <algorithm>
#include <cmath>
#include <cstdint>
#include <cstring>
namespace clip {
constexpr uint32_t kFaceKind = 0x364D3BDBu, kLid[2] = {0xA2DB6D0Au, 0x3CAA0E93u};   // face_l_eyelid, face_r_eyelid: the character's own left and right
constexpr int kLayers = 10, kLayerAt = 0x400, kLayerSize = 0xE0, kMostFrames = 9216, kCurves = 16;
constexpr uint32_t kMostBytes = 1u << 21;

inline bool there(uint64_t p) { return p >= 0x10000 && p < 0x7FFFFFFF0000ull; }
template <class T> T at(const uint8_t* b, size_t o) { T v; memcpy(&v, b + o, sizeof v); return v; }

// A stretch of packed bits, held to its end: past it everything reads as 0.
struct Bits {
    const uint8_t* b;
    uint32_t bytes;
    uint32_t word(uint64_t o) const { return o + 4 <= bytes ? at<uint32_t>(b, size_t(o)) : 0; }
    uint32_t get(uint64_t o, uint64_t p, uint32_t n) const {
        if (!n || n > 32) return 0;
        const uint64_t w = o + (p >> 5) * 4;
        const uint32_t s = uint32_t(p & 31);
        uint64_t v = uint64_t(word(w)) >> s;
        if (s + n > 32) v |= uint64_t(word(w + 4)) << (32 - s);
        return n == 32 ? uint32_t(v) : uint32_t(v) & ((1u << n) - 1);
    }
};

// Whole numbers in steps, kept as the bend from each frame to the next: blocks of 8 frames with a width each, over 8 lanes of words; every 64
// frames start from a stored value. OUT gets FRAMES values.
inline bool packed(const Bits& b, uint64_t o, uint32_t words, uint32_t counts, float step, float base, int frames, float* out) {
    const uint32_t offsetBits = counts & 255, valueBits = counts >> 8 & 255;
    const int chunks = (frames + 63) >> 6, blocks = (frames + 6) >> 3;
    if (valueBits > 32 || blocks > 8192) return false;
    static uint8_t widths[8192];
    uint64_t p = uint64_t(chunks) * (offsetBits + valueBits), total = 0;
    for (int i = 0; i < blocks; ++i) {
        uint32_t n = 0;
        while (!b.get(o, p++, 1)) if (++n > 32) return false;
        total += widths[i] = uint8_t(n);
    }
    const uint64_t head = (p + 31) >> 5, lanes = o + head * 4;
    if (head + ((total + 31) >> 5) * 8 != words) return false;
    int32_t value = 0, change = 0;
    uint64_t bit = 0;
    for (int i = 0, f = 0; i <= blocks; ++i) {
        if (!(i & 7) && i >> 3 < chunks) {
            value = int32_t(b.get(o, uint64_t(chunks) * offsetBits + uint64_t(i >> 3) * valueBits, valueBits)), change = 0;
            if (!i) out[f++] = float(value) * step + base;
        }
        if (i == blocks) break;
        const uint32_t n = widths[i], s = uint32_t(bit & 31);
        for (uint32_t lane = 0; lane < 8; ++lane) {
            const uint64_t w = lanes + ((bit >> 5) * 8 + lane) * 4;
            uint32_t z = 0;
            if (n) {
                uint64_t v = uint64_t(b.word(w)) >> s;
                if (s + n > 32) v |= uint64_t(b.word(w + 32)) << (32 - s);
                z = n == 32 ? uint32_t(v) : uint32_t(v) & ((1u << n) - 1);
            }
            change = int32_t(uint32_t(change) + ((z >> 1) ^ (0u - (z & 1)))), value = int32_t(uint32_t(value) + uint32_t(change));
            if (f < frames) out[f++] = float(value) * step + base;
        }
        bit += n;
    }
    return true;
}

// One stretch of an animation, already copied: the first part of each of the two TRACKs, on all its frames. HAS says which were found.
inline bool stretch(const uint8_t* mem, uint32_t bytes, const int* track, float (*out)[kMostFrames], bool* has, int& frames) {
    if (bytes < 32) return false;
    const Bits b{mem, bytes};
    const uint32_t rows = at<uint32_t>(mem, 12);
    frames = at<uint16_t>(mem, 22);
    const uint32_t stride = at<uint16_t>(mem, 24);
    const uint64_t d = 32, list = d + rows + uint64_t(stride) * frames;
    if (frames < 1 || frames > kMostFrames || list + 22 > bytes) return false;
    uint64_t name = list + 22, p = d, bit = 0;
    has[0] = has[1] = false;
    for (int type = 0; type < 11; ++type) {
        const uint32_t n = at<uint16_t>(mem, size_t(list) + 2 * size_t(type));
        for (uint32_t c = 0; c < n; ++c, name += 2) {
            if (name + 2 > bytes || p + 20 > bytes + 20ull) return false;
            const uint32_t word = at<uint16_t>(mem, size_t(name));
            int who = -1;
            for (int k = 0; k < 2; ++k) if (track[k] >= 0 && word >> 2 == uint32_t(track[k]) && ((word & 3) == 0 || type <= 1)) who = k;
            const auto real = [&](uint64_t o) { const uint32_t v = b.word(o); float f; memcpy(&f, &v, 4); return f; };
            const auto all = [&](float v) { if (who >= 0) { has[who] = true; for (int f = 0; f < frames; ++f) out[who][f] = v; } };
            const auto each = [&](uint32_t bits, auto of) {
                if (who >= 0) { has[who] = true; for (int f = 0; f < frames; ++f) out[who][f] = of(b.get(d + rows + uint64_t(stride) * f, bit, bits)); }
                bit += bits;
            };
            if (type <= 1) {
                all(real(p)), p += 12;
            } else if (type == 2) {
                all(real(p)), p += 4;
            } else if (type == 3) {
                each(32, [](uint32_t v) { float f; memcpy(&f, &v, 4); return f; });
            } else if (type == 4) {
                const float step = real(p + 4), base = real(p + 8);
                each(b.word(p), [&](uint32_t v) { return float(v) * step + base; }), p += 12;
            } else if (type == 5) {
                const uint32_t width = b.word(p + 4), words = b.word(p + 8);
                const float step = real(p + 12), base = real(p + 16);
                each(b.word(p), [&](uint32_t v) { return float(b.get(p + 20, uint64_t(v) * width, width)) * step + base; }), p += 20 + uint64_t(words) * 4;
            } else if (type == 10) {
                const uint32_t words = b.word(p);
                if (words < 4) return false;
                if (who >= 0) {
                    if (!packed(b, p + 16, words - 4, b.word(p + 4), real(p + 8), real(p + 12), frames, out[who])) return false;
                    has[who] = true;
                }
                p += uint64_t(words) * 4;
            } else if (type != 7 && type != 8) {
                return false;
            }
            if (p > bytes) return false;
        }
        if (n & 3) name += (4 - (n & 3)) * 2;
    }
    return p == d + rows && name <= bytes;
}

// The lids of one clip. A clip without them is kept too, so it isn't read again and again.
struct Curve {
    uint64_t clip = 0;
    uint32_t name = 0, used = 0;
    float length = 0, perSecond = 0;      // values a second of the clip
    int n = 0;                            // 0: no lids in it
    float least = 0, most = 0;
    float v[2][kMostFrames];
    float value(int side, float t) const {
        const float f = std::fmax(0.f, std::fmin(float(n - 1), t * perSecond));
        const int i = int(f);
        return i + 1 < n ? v[side][i] + (v[side][i + 1] - v[side][i]) * (f - float(i)) : v[side][n - 1];
    }
};

// READ(to, from, bytes) says false where nothing can be read.
template <class Read>
bool load(const Read& read, uint64_t where, Curve& c) {
    static uint8_t mem[kMostBytes];
    static float some[2][kMostFrames];
    c.n = 0, c.clip = where, c.name = 0, c.length = 0;
    uint8_t head[0x78], part[24], layer[56], anim[0x70], track[12];
    if (!there(where) || !read(head, where, sizeof head)) return false;
    c.name = at<uint32_t>(head, 0x58);
    const uint64_t partAt = at<uint64_t>(head, 0x68);
    if (!at<uint16_t>(head, 0x70) || !there(partAt) || !read(part, partAt, sizeof part)) return false;
    c.length = at<float>(part, 16);
    const uint64_t layers = at<uint64_t>(part, 0);
    const int count = at<uint16_t>(part, 8);
    if (!(c.length > 0.001f && c.length < 3600) || !there(layers) || count > 64) return false;
    for (int i = 0; i < count; ++i) {
        if (!read(layer, layers + 56 * uint64_t(i), sizeof layer)) return false;
        const uint64_t a = at<uint64_t>(layer, 0);
        if (!there(a) || !read(anim, a, sizeof anim)) continue;
        const int frames = at<uint16_t>(anim, 0x24), limit = at<uint16_t>(anim, 0x26), places = at<uint16_t>(anim, 0x58), tracks = at<uint16_t>(anim, 0x68);
        const float length = at<float>(anim, 0x28);
        const uint64_t placeList = at<uint64_t>(anim, 0x50), trackList = at<uint64_t>(anim, 0x60);
        if (frames < 1 || limit < 1 || limit > 65535 || !places || tracks > 4096 || !there(placeList) || !there(trackList)) continue;
        int mine[2] = {-1, -1};
        for (int t = 0; t < tracks; ++t) {
            if (!read(track, trackList + 12 * uint64_t(t), 12)) return false;
            for (int k = 0; k < 2; ++k) if (mine[k] < 0 && at<uint32_t>(track, 0) == kLid[k] && at<uint32_t>(track, 4) == kFaceKind) mine[k] = t;
        }
        if (mine[0] < 0 && mine[1] < 0) continue;
        float rate = at<float>(layer, 0x30);
        if (!(rate > 0.001f && rate < 1000)) rate = 1;
        const float fps = length > 0 ? float(frames - 1) / length : 30.f, start = at<float>(layer, 0x28), end = at<float>(layer, 0x2C);
        if (!(fps > 0.01f && fps < 1000) || !std::isfinite(start) || !std::isfinite(end)) continue;
        const int first = std::max(0, std::min(frames - 1, int(std::floor(std::fmin(1e6f, start * fps) + 0.5f)))), last = std::max(first, std::min(frames - 1, int(std::floor(std::fmin(1e6f, end * fps) + 0.5f))));
        const int every = (last - first) / kMostFrames + 1;   // a very long one is kept coarser
        int loaded = -1, inIt = 0, n = 0;
        bool has[2]{};
        for (int f = first; f <= last && n < kMostFrames; f += every, ++n) {
            const int s = std::min(f / limit, places - 1);
            if (s != loaded) {
                uint64_t o = 0;
                uint8_t size[8];
                if (!read(&o, placeList + 8 * uint64_t(s), 8) || !there(o) || !read(size, o, 8)) return c.n = 0, false;
                const uint64_t bytes = uint64_t(at<uint32_t>(size, 4)) + 32;
                if (bytes > kMostBytes || !read(mem, o, size_t(bytes)) || !stretch(mem, uint32_t(bytes), mine, some, has, inIt)) return c.n = 0, false;
                loaded = s;
            }
            for (int k = 0; k < 2; ++k) {
                const float v = has[k] ? some[k][std::min(f - s * limit, inIt - 1)] : 0.f;
                c.v[k][n] = std::isfinite(v) ? std::fmax(-1.5f, std::fmin(1.5f, v)) : 0.f;
            }
        }
        for (int k = 0; k < 2; ++k) if (mine[k] < 0) memcpy(c.v[k], c.v[1 - k], size_t(n) * 4);
        c.n = n, c.perSecond = fps * rate / float(every), c.least = 9, c.most = -9;
        for (int k = 0; k < 2; ++k) for (int f = 0; f < n; ++f) c.least = std::fmin(c.least, c.v[k][f]), c.most = std::fmax(c.most, c.v[k][f]);
        return true;
    }
    return true;
}

// May a layer move the lids? Its filter lists what it moves: none (0) stands for everything.
template <class Read>
bool lidsPass(const Read& read, uint64_t filter) {
    if (!filter) return true;
    uint8_t head[0x34], one[0x30];
    if (!there(filter) || !read(head, filter, sizeof head)) return false;
    const uint64_t list = at<uint64_t>(head, 0x28);
    const int n = at<uint16_t>(head, 0x30);
    if (!there(list) || !n || n > 2048) return false;
    for (int i = 0; i < n; ++i) {
        if (!read(one, list + 0x30 * uint64_t(i), sizeof one)) return false;
        if (at<uint32_t>(one, 0) == kLid[0] && at<uint32_t>(one, 0x28) == kFaceKind) return at<float>(one, 4) > 0.5f;
    }
    return false;
}

struct Layer { uint64_t clip = 0, filter = 0; uint32_t name = 0; bool pass = false; float when = -1, time = 0, share = 0; const Curve* curve = nullptr; };

// The curves of all characters, shared.
struct Store {
    Curve curve[kCurves];
    uint32_t clock = 0, loads = 0;
    // MAY: whether one may be read now; else it comes with the next picture.
    template <class Read>
    const Curve* get(const Read& read, uint64_t where, bool& may) {
        uint8_t name[4];
        if (!there(where) || !read(name, where + 0x58, 4)) return nullptr;
        const uint32_t called = at<uint32_t>(name, 0);
        Curve* old = &curve[0];
        for (Curve& c : curve) {
            if (c.clip == where && c.name == called) return c.used = ++clock, &c;
            if (c.used < old->used) old = &c;
        }
        if (!may) return nullptr;
        may = false, ++loads;
        load(read, where, *old);
        old->clip = where, old->name = called, old->used = ++clock;
        return old;
    }
};

struct Lids {
    Layer layer[kLayers];
    bool given = false;           // the game says where the lids are
    float at_[2] = {0, 0};        // left and right: 0 open, -1 shut, above 0 wide
    double moved = -1e9;          // when a layer's time last went on

    // PLAYER: the face's player; T: now, milliseconds.
    template <class Read>
    void look(const Read& read, Store& store, uint64_t player, double t) {
        uint8_t all[kLayers * kLayerSize];
        given = false, at_[0] = at_[1] = 0;
        if (!there(player) || !read(all, player + kLayerAt, sizeof all)) return;
        bool may = true;
        for (int i = 0; i < kLayers; ++i) {
            const uint8_t* l = all + i * kLayerSize;
            Layer& a = layer[i];
            const uint64_t was = a.clip, which = at<uint64_t>(l, 0x20), filter = at<uint64_t>(l, 0x90);
            const float now = at<float>(l, 0x54), end = at<float>(l, 0x88), begun = at<float>(l, 0x10) + at<float>(l, 0x14), rate = at<float>(l, 0x18);
            if (now != a.when) a.when = now, moved = t;
            a.curve = nullptr, a.share = 0;
            if (which != was || !which) a.clip = which, a.name = 0;
            if (!which || end == 0 || !(now >= begun) || !(rate > 0 && rate < 100)) continue;
            if (filter != a.filter || which != was) a.filter = filter, a.pass = lidsPass(read, filter);
            if (!a.pass) continue;
            const Curve* c = store.get(read, which, may);
            if (!c) continue;
            a.name = c->name;
            if (c->n < 1) continue;
            const float in = at<float>(l, 0x28), out = at<float>(l, 0x2C), gone = now - begun;
            float at_time = at<float>(l, 0x60) * c->length + gone * rate, left = 1e9f;
            const bool again = at<uint32_t>(l, 0x50) & 1;   // played now and then, not on and on
            if (at_time > c->length) {
                if (again || end < 1e6f) { if (at_time > c->length + 0.1f) continue; at_time = c->length; }
                else at_time = std::fmod(at_time, c->length);
            }
            if (again) left = (c->length - at_time) / rate;
            float share = in > 0.001f && in < 10 ? std::fmin(1.f, gone / in) : 1.f;
            if (again && out > 0.001f && out < 10) share = std::fmin(share, std::fmax(0.f, left / out));
            if (!std::isfinite(at_time) || !std::isfinite(share)) continue;
            a.curve = c, a.time = at_time, a.share = share;
            for (int k = 0; k < 2; ++k) at_[k] += (c->value(k, std::fmax(0.f, at_time)) - at_[k]) * share;
            given = true;
        }
        if (t - moved > 500) given = false;   // far away the game lets a face rest
    }
    float shut(int side) const { return std::fmax(0.f, std::fmin(1.f, -at_[side])); }
    float shut() const { return std::fmax(shut(0), shut(1)); }
};
}  // namespace clip
