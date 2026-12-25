// The game's own face controls of a character, read only: eyeballs and lids as its animations move them.
//
// A character's animation frame is a row of floats, and a list says what lies where in it: entries of 12 bytes, sorted,
// +0 the control's name (joaat), +4 its kind, +8 its type (3: two axes, 4: one value), +0xA where it lies in the row. The list is
// {entries +0, bytes of a row +0x34, how many entries +0x30}. A place nobody has filled holds four bytes of FF. The way to a character's
// list: its number (+0x9C) -> entity -> a component's +8, the object -> of that the component with the frame's own type number ->
// +0x18 {row, list}. The first steps are the ones Kerosene's body page takes; the last is what the game's own look-at code does.
#pragma once
#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <cstring>

namespace face {

constexpr uint32_t kKind = 0x364D3BDBu;                                                      // the kind of all face controls
constexpr int kEyes = 4;
constexpr uint32_t kName[kEyes] = {0x1DD10849u, 0x64495675u, 0x3CAA0E93u, 0xA2DB6D0Au};      // two eyeballs, two lids
constexpr uint32_t kEntityOf = 0x04D9FA40u, kOuterType = 0x0ABC3B18u, kFrameType = 0x0ABC3AD8u;
constexpr uint8_t kEntityOfStart[16] = {0x48, 0x83, 0xEC, 0x28, 0xE8, 0x17, 0x00, 0x00, 0x00, 0x48, 0x85, 0xC0, 0x74, 0x09, 0x48, 0x8B};
constexpr int kMost = 6000, kFaceMost = 700;

struct Entry { uint32_t name, kind; uint8_t type, flags; uint16_t at; };
static_assert(sizeof(Entry) == 12);

struct List {
    const uint8_t *frame = nullptr, *list = nullptr, *entries = nullptr;
    int count = 0, bytes = 0, faces = 0;
    int at[kEyes] = {-1, -1, -1, -1};
    uint8_t type[kEyes]{};
    uint32_t name[kFaceMost]{};
    uint16_t place[kFaceMost]{};
};

// READ(to, from, bytes): copies the game's memory, false when it isn't there.
template <class Read>
const uint8_t* component(const Read& read, const uint8_t* object, uint8_t type) {
    uint8_t slot[6];
    if (!object || !read(slot, object + 0x18 + size_t(type) * 6, sizeof slot)) return nullptr;
    for (const uint8_t s : slot)
        if (s != 0x1E) {
            const uint8_t* c = nullptr;
            return s < 0x1E && read(&c, object + 0xA0 + size_t(s) * 8, 8) ? c : nullptr;
        }
    return nullptr;
}

// Where the frame of the character is; ENTITY is what the game gives for its number. nullptr or the step that failed.
template <class Read>
const char* find(const Read& read, const uint8_t* base, const uint8_t* entity, const uint8_t*& holder) {
    uint8_t outer = 0, own = 0;
    holder = nullptr;
    if (!entity) return "no entity";
    if (!read(&outer, base + kOuterType, 1) || !read(&own, base + kFrameType, 1)) return "no type numbers";
    const uint8_t *a = component(read, entity, outer), *object = nullptr;
    if (!a || !read(&object, a + 8, 8) || !object) return "no object";
    const uint8_t* c = component(read, object, own);
    if (!c || !read(&holder, c + 0x18, 8) || !holder) return holder = nullptr, "no frame";
    return nullptr;
}

// Reads the list. SCRATCH holds kMost entries. nullptr or what is wrong with it.
template <class Read>
const char* readList(const Read& read, const uint8_t* holder, List& out, Entry* scratch) {
    out = List{};
    const uint8_t* two[2]{};
    uint8_t head[0x38];
    if (!read(two, holder, sizeof two) || !two[0] || !two[1] || !read(head, two[1], sizeof head)) return "no list";
    uint32_t n, bytes;
    memcpy(&out.entries, head, 8), memcpy(&n, head + 0x30, 4), memcpy(&bytes, head + 0x34, 4);
    if (!out.entries || n < 1 || n > uint32_t(kMost) || bytes < 16 || bytes > 4 * 65536 + 64) return "a list that makes no sense";
    if (!read(scratch, out.entries, n * sizeof(Entry))) return "the list can't be read";
    out.frame = two[0], out.list = two[1], out.count = int(n), out.bytes = int(bytes);
    for (uint32_t i = 0; i < n; ++i) {
        const Entry& e = scratch[i];
        if (e.kind != kKind || size_t(e.at) * 4 + 16 > bytes) continue;
        if (out.faces < kFaceMost) out.name[out.faces] = e.name, out.place[out.faces++] = e.at;
        for (int k = 0; k < kEyes; ++k) if (e.name == kName[k]) out.at[k] = e.at, out.type[k] = e.type;
    }
    return nullptr;
}

inline bool empty(float v) { uint32_t b; memcpy(&b, &v, 4); return (b & 0x7F800000u) == 0x7F800000u; }   // not filled, or not a number

inline bool pointer(const uint8_t* p) { const auto v = reinterpret_cast<uintptr_t>(p); return v >= 0x10000 && v < 0x7FFFFFFF0000ull && !(v & 7); }

}  // namespace face
