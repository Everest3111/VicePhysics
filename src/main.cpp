// VicePhysics: a ViceHook plugin that moves the tail, ears and hair of custom characters (game build 1.0.2.1 only).
// The player's head is tiny in first person, and the tail swings on springs (tail.h), on every Jason and Lucia there is:
// the one played, the other one standing by, and the separate bodies that cutscenes use.
//
// Where it works. The game poses a skeleton in a job (0x048AB3F0) that calls the pose function (0x04DA5740). VI-Emotes,
// ViceHook and Kerosene all hook the START of that function. We hook the five bytes right AFTER the call
// (0x048AB43B: test r15,r15 / je), so all of theirs has run and the order in which the mods load doesn't matter.
// There rbx = skeleton, rsi = animation frame, rdi = the bones' places in it.
//
// A skeleton: +0 pose buffer, +0x1D0 bones of the first part, +0x1D4 all bones, +0x1D8 posed slots (P). Buffer: P local entries of 48
// bytes (rotation xyzw, position, scale), one root entry, P object-space entries, then an int16 slot per bone (-1: not posed).
//
// Settings: a page of its own in Kerosene's menu (F4, Addons), changed while playing; Kerosene keeps the values. Without Kerosene the
// defaults count.
//
// No keys, no files, no native hooks. No thread_local and no guarded statics: the layer moves the game's thread storage.
#include "natives.h"
#include "tail.h"
#include "hair.h"
#include "arm.h"
#include "character.h"
#include "eyes.h"
#include "kerosene_addon.h"

#include <algorithm>
#include <atomic>
#include <cmath>
#include <cstdarg>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <initializer_list>

namespace {

constexpr uint32_t kBuild = 1794606036u;  // the executable's stamp, Xbox Series 1.0.2.1
constexpr uint32_t kAfterPose = 0x048AB43Bu;
constexpr uint32_t kPoseBody = 0x04DA594Fu, kEntityRef = 0x0526E340u, kSkeletonOf = 0x04E258A0u;

struct Sig { const char* what; uint32_t rva; int n; uint8_t b[40]; };
// The pose function's start is not checked: other mods change it. Its loop, further in, shows the layout above.
const Sig kSigs[] = {
    {"pose job", 0x048AB42Du, 9, {0x48, 0x89, 0xD9, 0x48, 0x89, 0xF2, 0x49, 0x89, 0xF8}},
    {"after the pose", kAfterPose, 13, {0x4D, 0x85, 0xFF, 0x74, 0x18, 0x48, 0x8D, 0x74, 0x24, 0x28, 0x48, 0x89, 0xF1}},
    {"end of the pose job", 0x048AB458u, 4, {0xB0, 0x01, 0x48, 0x83}},
    {"pose loop", kPoseBody, 30, {0x48, 0x63, 0x83, 0xD8, 0x01, 0x00, 0x00, 0x48, 0x8B, 0x33, 0x4C, 0x8D, 0x3C, 0x40, 0x49,
                                  0xC1, 0xE7, 0x05, 0x49, 0x01, 0xF7, 0x66, 0x43, 0x83, 0x7C, 0x67, 0x30, 0xFF, 0x74, 0xCE}},
    {"entity of a ped", kEntityRef, 10, {0x56, 0x48, 0x83, 0xEC, 0x20, 0xE8, 0x86, 0x8F, 0x1C, 0xFB}},
    {"skeleton of a ped", kSkeletonOf, 16, {0x56, 0x48, 0x83, 0xEC, 0x20, 0x48, 0x89, 0xCE, 0xE8, 0x43, 0x00, 0x00, 0x00, 0x48, 0x85, 0xC0}},
};

constexpr uint32_t kJason = 0x1545B75Du, kLucia = 0x3F959856u;   // the models as the game gives them; a cutscene's bodies have the same
constexpr int kHeadTag = 0x5226, kPelvisTag = 0xDB88;
// The tail's bones from the hips to the tip: spare bones that the game's attachment list hangs nothing on, that no clothing piece uses, and
// that carry no other bone (the first carries only the last). NOT the *_Root bones of the holsters: animation can put the gun bones under them
// straight onto their parent, and the gun then hangs in the tail.
constexpr int kTailTag[tail::N] = {0x48FD, 0xAA0B, 0xA729, 0xDFC5, 0x400A, 0x9FD3};
constexpr int kArmTag[2][3] = {{0x93F1, 0xD1AB, 0x872E}, {0xB3F1, 0xD3AB, 0x590E}};   // left and right: upper arm, forearm, hand
constexpr float kTiny = 0.01f;       // the head's size in first person, and the tail's in a closed vehicle
// Where the hidden tail goes: metres from its first joint's rest place, forward (away from the tail) and up. Tried out on both models:
// inside the body, nothing sticks out but a small tuft on Jason.
constexpr float kInside[2][2] = {{0.190f, 0.104f}, {0.056f, -0.140f}};
constexpr float kFold = 0.35f;       // seconds the tail takes to go in or come out
constexpr float kCamNear = 0.60f;    // metres from the head's joint: the camera sits in the head
constexpr float kCamPhone = 0.25f;   // the same with the phone out: a selfie is taken from an arm's length and needs the head
constexpr float kCamRead = 0.90f;    // the game's own camera when the phone is read: 0.36 to 0.47 m from the head; in scans, calls and with gadgets 1.9 m and more
constexpr int kFarFrames = 4;        // so many frames in a row away from the head before it is shown again
constexpr float kCut = 1.05f;        // radians: turned more than this in one frame = placed anew
constexpr float kJump = 8.0f;        // a head that moved further than this in one frame was put somewhere else, it didn't travel

// Where the game itself wants a body to look: bones that hang on nothing. The first two point along their y axis in the space the body is posed
// in (the body looks along +y there) and come from the animations; seen in play the focus mostly goes with the head or stays level when the
// head doesn't, so they are only written into the log. The third is a place, set by the game while it plays: the head turns to it, the eyes do too.
constexpr int kFocusTag[3] = {0x96FB, 0x4594, 0x68BB};   // OH_FocusDirection_02, OH_EyelineDirection_02, OH_LookTarget

constexpr int kMaxBones = 2048, kMaxUnder = 256;

struct Entry { float q[4], t[4], s[4]; };
static_assert(sizeof(Entry) == 48, "a pose entry is 48 bytes");

// The ears, the mane and the hair, where the model has them.
struct HairPlan {
    int chains, head;
    tail::Q upright;                       // the head's turn at rest
    struct One { hair::Shape shape; int16_t joint[2], up[2]; } one[hair::kChains];
};

// An arm: its three joints, and everything that hangs on them with the joint it goes with (0 upper arm, 1 forearm, 2 hand).
struct ArmPlan { bool there; int16_t joint[3], up[3], count, below[kMaxUnder]; uint8_t with[kMaxUnder]; };

// What the pose threads need to know about one body's skeleton. Written by the script into the next one of the ring, then published.
struct Plan {
    const uint8_t* skel;
    const uint8_t* part;          // its first part: another body put at the same address has another one, or another number of bones
    int bones, head, pelvis, under;
    int who;                      // whose settings: 0 Jason's, 1 Lucia's
    int16_t below[kMaxUnder];     // the bones under the head
    bool tail;
    tail::Shape shape;
    tail::Q upright;              // the hips' turn at rest
    tail::V inside;               // the point the hidden tail shrinks to, against the hips
    int16_t joint[tail::N], up[tail::N];   // the tail's bones and their parents
    int16_t child[16], childOf[16];        // bones hanging on a tail bone that are not tail bones themselves, and on which
    int children;
    HairPlan hair;
    tail::Q skull;                // the head's turn at rest
    ArmPlan arm[2];
    struct { bool there; int16_t joint[eyes::kBones], up[eyes::kBones]; tail::Q q[eyes::kBones]; eyes::Table of; } eyes;
    int16_t focus[3];   // q: their turns at rest
};
// A body as the scripts saw it last.
struct Body {
    double turned;                // radians, all turns added up
    tail::V speed;                // world, metres a second
    float facing;                 // radians, 0 = north, left positive
    bool limp, car, water, hide, indoors, handsBusy, freshHair, fresh; // fresh: put somewhere else since the last pass
};
// A ragdoll is written into the skeleton after our place, so there the tail hangs on the hips as that last left them.
struct Last { bool good; Entry hips, up[tail::N]; };

// One body with a tail. The script fills it in; the pose threads read the plan and swing the tail.
struct Track {
    // the script's own
    Ped ped{};
    bool used = false, wasTail = false, haveFacing = false, ragdoll = false, swims = false;
    int swimTold = 0;
    double swimSince = 0;
    uint32_t model = 0;
    const uint8_t* skel = nullptr;
    const uint8_t* part = nullptr;
    int bones = 0, planAt = 0;
    tail::Shape shown{};
    double turned = 0, turnLow = 0, turnHigh = 0, since = 0, ragSum = 0;
    float facing0 = 0, ragMost = 0;
    uint32_t ragTicks = 0;
    double handSince = 0;         // since when a hand is at the mouth; -1: told
    float openFast = 0;           // the fastest on a bike or a boat since the last report, metres a second
    Vector3 at0{};
    Plan plans[4]{};
    // passed between the two; Body, Last and the numbers under g_lock
    std::atomic<const Plan*> plan{nullptr};
    std::atomic<bool> newTail{false};
    std::atomic<uint32_t> passes{0}, swung{0};
    Body body{};
    Last last{};
    Entry tipLocal{};             // the last tail bone's local entry as we wrote it
    double costMs = 0, costMost = 0, hairMs = 0, hairMost = 0;
    float hairBent = 0;           // the most a joint of ears or hair was bent, radians
    uint32_t hairPasses = 0;
    tail::V phoneHand[2]{};       // the wrists while the phone is out, as wrist below, and how often they were measured
    uint32_t phoneSeen = 0;
    tail::V wrist[2]{};           // against the head, metres: sideways, backwards, up
    float reached[2]{}, reachedMost = 0;   // the share of the way to the avatar's mouth added now, and the most since the last report
    float swing = 0;              // the furthest the tip was from its rest place, metres
    float lean = 0;               // how far the pose tips the hips from upright, radians
    float yawLow = 0, yawHigh = 0;    // how far the pose itself turned the hips, radians
    // the pose thread's own, under busy (a body is posed once a frame)
    std::atomic_flag busy = ATOMIC_FLAG_INIT;
    tail::Chain chain;
    double at = 0, turned0 = 0;
    float folded = 0;             // 0 the whole tail, 1 hidden
    std::atomic_flag armBusy = ATOMIC_FLAG_INIT;    // guards the next two
    double armAt = 0;
    float armFree = 1;            // 0: the hands are needed for something else
    std::atomic_flag hairBusy = ATOMIC_FLAG_INIT;   // guards what follows
    hair::Chain lock[hair::kChains];
    const uint8_t* hairOf = nullptr;
    float laidDown = 0;           // 0 as the model has them, 1 folded under a roof
    double hairAt = 0, hairTurned = 0, flickAt[hair::kChains]{};
    tail::V hairSpeed{};
    uint32_t dice = 0x2545F491u;
    tail::V speed0{};
    std::atomic_flag eyeBusy = ATOMIC_FLAG_INIT;    // guards the next five
    eyes::Eyes eye;
    const uint8_t* eyeOf = nullptr;
    double eyeAt = 0, eyeTurned = 0;
    float lying = 0;              // how long it has been lying still, seconds
    Entry eyeLocal[eyes::kBones]{};          // the bones' local entries as we wrote them, and how often; under g_lock
    uint32_t eyePasses = 0;
    double eyeMs = 0, eyeMost = 0;   // what they cost
    float targetFor = 9, targetX = 0, targetY = 0;   // seconds since the game last had a look target, and where it was, radians; the pose thread's own
    // for the log, under g_lock: degrees, left and up positive; the head against the body, then each bone against the body
    struct Gaze { bool there[3], says[3], follows; float headX, headY, x[3], y[3], eyeX, eyeY, far_; } gaze{};
    uint32_t eyeCount = 0;
};

HMODULE g_self = nullptr;
uint8_t* g_base = nullptr;
constexpr int kTracks = 8;
character::Own g_own[2];         // Jason's and Lucia's own files, if there are any
Track g_track[kTracks];           // the first is the one played
std::atomic<const uint8_t*> g_headOf{nullptr};   // the skeleton whose head gets g_size: only the player's
std::atomic<float> g_size{1.0f};
std::atomic<uint32_t> g_applied{0};
std::atomic<bool> g_phoneOut{false};             // the one played has the phone out: measure the hands
std::atomic<bool> g_dead{false};
std::atomic<int> g_log{1};                       // the switch in the menu; off: nothing is watched or measured either, only what goes wrong is written
std::atomic_flag g_lock = ATOMIC_FLAG_INIT;
double g_qpcMs = 0;

// ---- the settings ----------------------------------------------------------------------------
// Written by Kerosene's menu, read by the pose threads and the script; each value stands alone, so plain atomics do.
struct Setting { const char *label, *what, *fmt; int low, high, step, normal; };
enum { kStiff, kSwing, kSettle, kIdle, kHips, kBendMost, kSwim, kLoosen, kEars, kEarStiff, kEarStop, kEarBend, kEarWind, kEarBounce, kFlicks, kHairStiff, kHair, kFront, kHairStop, kHairBend, kWind, kBounce, kSettings };
const Setting kSetting[kSettings] = {
    {"Stiffness", "How strongly the tail is pulled back to its shape. Low: soft and heavy. High: firm and quick.", "%d%%", 50, 200, 5, 100},
    {"Side Swing", "How loosely it swings left and right when you turn.", "%d%%", 50, 200, 5, 100},
    {"Settle Speed", "How soon it stops swinging. Low: swings on for long. High: it only drifts back.", "%d%%", 60, 250, 5, 100},
    {"Idle Sway", "How much it sways by itself on land. 0: not at all.", "%d%%", 0, 300, 10, 100},
    {"Walking Sway", "How much of your hips' swaying in a walk is passed on to the tail.", "%d%%", 0, 100, 5, 25},
    {"Maximum Bend", "How far each of the six joints may bend.", "%d deg", 15, 60, 1, 43},
    {"Swimming Looseness", "How loose it is and how wide it sweeps in water.", "%d%%", 50, 200, 5, 100},
    {"Turn Looseness", "How far it is left behind and drifts after a quick turn. 0: no more than otherwise.", "%d%%", 0, 200, 10, 100},
    {"Ear Movement", "How loose the ears are. 0: they stand still.", "%d%%", 0, 200, 10, 100},
    {"Ear Stiffness", "How strongly they are pulled back upright. Low: floppy. High: firm.", "%d%%", 50, 200, 5, 100},
    {"Ear Settle Speed", "How soon the ears stop swinging.", "%d%%", 50, 250, 10, 100},
    {"Ear Maximum Bend", "How far they may swing out.", "%d%%", 30, 150, 5, 100},
    {"Ears in the Wind", "How much they blow back when you move fast. 0: not at all.", "%d%%", 0, 300, 10, 100},
    {"Ear Bounce", "How much they bob with every step. 0: hardly at all.", "%d%%", 0, 200, 10, 100},
    {"Ear Flicks", "How often an ear flicks by itself. 0: never.", "%d%%", 0, 300, 25, 100},
    {"Hair Stiffness", "How strongly it is pulled back to its shape. Low: soft. High: firm.", "%d%%", 50, 200, 5, 100},
    {"Hair Movement", "How loose it is. 0: it stays still.", "%d%%", 0, 200, 10, 100},
    {"Front Hair Movement", "The same for the front hair alone. 0: it stays still.", "%d%%", 0, 200, 10, 100},
    {"Hair Settle Speed", "How soon it stops swinging.", "%d%%", 50, 250, 10, 100},
    {"Hair Maximum Bend", "How far it may swing out.", "%d%%", 30, 100, 5, 100},
    {"Hair in the Wind", "How much it blows back when you move fast. 0: not at all.", "%d%%", 0, 300, 10, 100},
    {"Hair Bounce", "How much it bobs with every step. 0: hardly at all.", "%d%%", 0, 200, 10, 100},
};
constexpr int kLuciaBounce = 30;   // her hair is short and light and bobbed too much in a walk
int normalOf(int who, int what) { return who == 1 && what == kBounce ? kLuciaBounce : kSetting[what].normal; }
const char* const kPage[4] = {"Jason's Tail", "Lucia's Tail", "Jason's Ears and Mane", "Lucia's Ears and Hair"};
std::atomic<int> g_set[2][kSettings] = {{100, 100, 100, 100, 25, 43, 100, 100, 100, 100, 100, 100, 100, 100, 100, 100, 100, 100, 100, 100, 100, 100}, {100, 100, 100, 100, 25, 43, 100, 100, 100, 100, 100, 100, 100, 100, 100, 100, 100, 100, 100, 100, 100, kLuciaBounce}};
std::atomic<int> g_tailOn{1}, g_hideHead{1}, g_hideTail{1}, g_foldEars{1}, g_phoneView{1}, g_hideBoat{0}, g_hideBike{0};
constexpr int kReachOut = 6, kReachUp = 3;   // (also in the menu's help lines) from the lips of the game's heads to the middle of the avatars' mouths, measured on the models at rest
std::atomic<int> g_reachOn{1}, g_reachOut{kReachOut}, g_reachUp{kReachUp};   // hands to the avatar's mouth: on, centimetres forward and up

// The eyes have pages of their own.
enum { kBlinks, kBlinkSpeed, kLookSide, kLookHigh, kLookSpeed, kLookOften, kLookTurn, kLidsAlong, kDroop, kEyeSettings };
const Setting kEyeSetting[kEyeSettings] = {
    {"Blinking", "How often the eyes blink. 0: never.", "%d%%", 0, 300, 10, 100},
    {"Blink Speed", "How fast the lids close and open. Low: slow and tired. High: a quick flick.", "%d%%", 30, 200, 10, 100},
    {"Look Sideways", "How far the pupils turn to the left and right at most. From about 25 on they go under the lids.", "%d deg", 0, 35, 1, 18},
    {"Look Up and Down", "How far the pupils turn up and down at most. From about 17 on they go under the lids.", "%d deg", 0, 25, 1, 12},
    {"Look Speed", "How fast the eyes jump from one place to the next. Low: they glide.", "%d%%", 10, 300, 10, 100},
    {"Look Changes", "How often the eyes look somewhere else. 0: straight ahead.", "%d%%", 0, 300, 10, 100},
    {"Look into Turns", "How much the eyes look to the side you turn to. 0: not at all.", "%d%%", 0, 200, 10, 100},
    {"Eyelids Follow", "How much the eyelids go along with the pupils. 0: they stay.", "%d%%", 0, 150, 10, 60},
    {"Sleepy Eyes", "How far the eyelids hang down. 0: wide open.", "%d%%", 0, 80, 5, 0},
};
const char* const kEyePage[2] = {"Jason's Eyes", "Lucia's Eyes"};
std::atomic<int> g_eye[2][kEyeSettings] = {{100, 100, 18, 12, 100, 100, 100, 60, 0}, {100, 100, 18, 12, 100, 100, 100, 60, 0}};
std::atomic<int> g_eyeHold[2] = {0, 0};   // eyes::Hold, to try the limits out; never kept
const char* const kEyeHold[] = {"Off", "Left", "Right", "Up", "Down", "Closed"};
std::atomic<int> g_eyeFollow{0};  // looks where the game's own animations look
std::atomic<int> g_eyeShut{1};   // closed when knocked down or lying still

tail::Tune tuneOf(int who) {
    int v[kSettings];
    for (int i = 0; i < kSettings; ++i) v[i] = std::max(kSetting[i].low, std::min(kSetting[i].high, g_set[who][i].load(std::memory_order_relaxed)));
    tail::Tune t;
    t.stiff = float(v[kStiff]) / 100, t.swing = float(v[kSwing]) / 100, t.settle = float(v[kSettle]) / 100, t.idle = float(v[kIdle]) / 100;
    t.hipSway = float(v[kHips]) / 100, t.wet = float(v[kSwim]) / 100, t.loosen = float(v[kLoosen]) / 100;
    t.bend = v[kBendMost] == kSetting[kBendMost].normal ? tail::kBend : float(v[kBendMost]) / 57.29578f;
    return t;
}

struct Hold {                       // a short lock; nothing slow is done inside
    Hold() { while (g_lock.test_and_set(std::memory_order_acquire)) YieldProcessor(); }
    ~Hold() { g_lock.clear(std::memory_order_release); }
};
double nowMs() {
    LARGE_INTEGER t;
    QueryPerformanceCounter(&t);
    return double(t.QuadPart) * g_qpcMs;
}

// ---- the hook's stub -----------------------------------------------------------------------
// In a page of its own that is never freed: a game thread can be in it while the plugin goes. It counts who is inside.
struct Stub {
    void* volatile cb;
    volatile LONG busy;
    uint32_t pad;
    uint64_t on, skip;             // where the game's code goes on: r15 set, r15 null
    RUNTIME_FUNCTION rf;
    uint8_t unwind[16];
    uint8_t code[128];
};
Stub* g_stub = nullptr;
int g_hook = 0;

void put(uint8_t*& p, std::initializer_list<uint8_t> b) { for (uint8_t x : b) *p++ = x; }
void putRel(uint8_t*& p, const volatile void* to) {
    const int32_t r = int32_t(reinterpret_cast<intptr_t>(const_cast<const void*>(to)) - reinterpret_cast<intptr_t>(p + 4));
    memcpy(p, &r, 4);
    p += 4;
}

Stub* makeStub() {
    auto* s = static_cast<Stub*>(VirtualAlloc(nullptr, 0x1000, MEM_RESERVE | MEM_COMMIT, PAGE_EXECUTE_READWRITE));
    if (!s) return nullptr;
    s->on = reinterpret_cast<uint64_t>(g_base + kAfterPose + 5);       // 0x048AB440
    s->skip = reinterpret_cast<uint64_t>(g_base + kAfterPose + 5 + 0x18);  // 0x048AB458
    uint8_t* p = s->code;
    put(p, {0xF0, 0xFF, 0x05}), putRel(p, &s->busy);          // lock inc [busy]
    put(p, {0x48, 0x8B, 0x05}), putRel(p, &s->cb);            // mov rax, [cb]
    put(p, {0x48, 0x85, 0xC0, 0x74, 0x0B});                   // test rax, rax; je over the call
    put(p, {0x48, 0x89, 0xD9, 0x48, 0x89, 0xF2, 0x49, 0x89, 0xF8, 0xFF, 0xD0});  // mov rcx,rbx; mov rdx,rsi; mov r8,rdi; call rax
    put(p, {0xF0, 0xFF, 0x0D}), putRel(p, &s->busy);          // lock dec [busy]
    put(p, {0x4D, 0x85, 0xFF, 0x74, 0x06});                   // test r15, r15; je to the second jump
    put(p, {0xFF, 0x25}), putRel(p, &s->on);
    put(p, {0xFF, 0x25}), putRel(p, &s->skip);
    // The job's own frame, so a stack walk gets through: push r15, r14, rsi, rdi, rbx; sub rsp, 30h.
    const uint8_t uw[16] = {0x01, 0x00, 0x06, 0x00, 0x00, 0x52, 0x00, 0x30, 0x00, 0x70, 0x00, 0x60, 0x00, 0xE0, 0x00, 0xF0};
    memcpy(s->unwind, uw, sizeof uw);
    const auto b = reinterpret_cast<uintptr_t>(s);
    s->rf.BeginAddress = DWORD(reinterpret_cast<uintptr_t>(s->code) - b);
    s->rf.EndAddress = DWORD(reinterpret_cast<uintptr_t>(p) - b);
    s->rf.UnwindData = DWORD(reinterpret_cast<uintptr_t>(s->unwind) - b);
    RtlAddFunctionTable(&s->rf, 1, b);
    FlushInstructionCache(GetCurrentProcess(), s, 0x1000);
    return s;
}

// ---- on the pose threads --------------------------------------------------------------------
bool finite3(const float* v) { return std::isfinite(v[0]) && std::isfinite(v[1]) && std::isfinite(v[2]); }

tail::Q qOf(const Entry& e) { return {e.q[0], e.q[1], e.q[2], e.q[3]}; }
tail::V vOf(const Entry& e) { return {e.t[0], e.t[1], e.t[2]}; }

// Puts a bone at an object-space place; its local entry is worked out against UP, its parent.
void setBone(Entry& local, Entry& object, const Entry& up, tail::Q q, tail::V t) {
    object.q[0] = q.x, object.q[1] = q.y, object.q[2] = q.z, object.q[3] = q.w;
    object.t[0] = t.x, object.t[1] = t.y, object.t[2] = t.z;
    const tail::Q back = tail::conj(qOf(up)), lq = tail::norm(tail::mul(back, q));
    const tail::V d = tail::rot(back, t - vOf(up));
    local.q[0] = lq.x, local.q[1] = lq.y, local.q[2] = lq.z, local.q[3] = lq.w;
    auto over = [](float x, float s) { return std::fabs(s) > 1e-3f ? x / s : x; };
    local.t[0] = over(d.x, up.s[0]), local.t[1] = over(d.y, up.s[1]), local.t[2] = over(d.z, up.s[2]);
}

template <class SlotOf>
void swing(Track& tr, const Plan& plan, Entry* local, Entry* object, const SlotOf& slotOf) {
    using namespace tail;
    int k[N], up[N];
    const int hips = slotOf(plan.pelvis);
    if (hips < 0) return;
    for (int i = 0; i < N; ++i)
        if ((k[i] = slotOf(plan.joint[i])) < 0 || (up[i] = slotOf(plan.up[i])) < 0) return;
    if (tr.busy.test_and_set(std::memory_order_acquire)) return;   // two passes at once: never seen, but then only one swings
    struct Free { std::atomic_flag& f; ~Free() { f.clear(std::memory_order_release); } } freeIt{tr.busy};
    Chain& chain = tr.chain;
    const double t0 = nowMs();
    Body body;
    Last last;
    {
        Hold h;
        body = tr.body, last = tr.last;
        tr.body.fresh = false;
    }
    const bool anew = tr.newTail.exchange(false);
    if (anew || body.fresh) chain.reset(), tr.turned0 = body.turned, tr.speed0 = body.speed;
    const bool limp = body.limp && last.good, still = !g_tailOn.load(std::memory_order_relaxed);
    if (still && (body.limp || (!body.hide && tr.folded <= 0))) return void(tr.folded = 0);   // movement switched off: the game's own pose
    const Entry& hold = limp ? last.hips : object[hips];
    Input in{};
    in.tune = tuneOf(plan.who);
    in.hips = {norm(qOf(hold)), vOf(hold)};
    in.limp = limp, in.car = body.car, in.water = body.water, in.pace = len(body.speed);
    in.dt = tr.at > 0 ? float((t0 - tr.at) / 1000) : 1.f;
    in.turn = float(body.turned - tr.turned0);
    const V dv = body.speed - tr.speed0;
    const float c = std::cos(-body.facing), s = std::sin(-body.facing);
    in.speedUp = {c * dv.x - s * dv.y, s * dv.x + c * dv.y, dv.z};
    tr.at = t0, tr.turned0 = body.turned, tr.speed0 = body.speed;
    chain.upright = plan.upright;
    Place out[N];
    if (still) for (int i = 0; i < N; ++i) out[i] = {qOf(object[k[i]]), vOf(object[k[i]])};
    else if (!chain.step(plan.shape, in, out)) return;
    // In a closed vehicle the tail draws together inside the body: all joints to one point, tiny.
    const float to = body.hide && !limp ? 1.f : 0.f, most = in.dt / kFold;
    tr.folded = anew || body.fresh || in.dt > 0.3f ? to : tr.folded + std::fmax(-most, std::fmin(most, to - tr.folded));
    const float fold = tr.folded * tr.folded * (3 - 2 * tr.folded), size = 1 + (kTiny - 1) * fold;
    if (fold > 0) {
        const V point = in.hips.t + rot(in.hips.q, plan.inside);
        for (int i = 0; i < N; ++i) {
            const Q q = norm(mul(in.hips.q, plan.shape.joint[i].q)), a = out[i].q;
            const float side = q.x * a.x + q.y * a.y + q.z * a.z + q.w * a.w < 0 ? -1.f : 1.f;
            out[i].q = norm(Q{a.x + (q.x * side - a.x) * fold, a.y + (q.y * side - a.y) * fold, a.z + (q.z * side - a.z) * fold, a.w + (q.w * side - a.w) * fold});
            out[i].t = out[i].t + (point - out[i].t) * fold;
        }
    }
    // what hangs on a tail bone stays where the game has it
    Entry keep[16];
    int kid[16];
    for (int i = 0; i < plan.children; ++i)
        if ((kid[i] = slotOf(plan.child[i])) >= 0) keep[i] = object[kid[i]];
    if (fold > 0) {   // sizes first: the places below are worked out against them. A joint on another tail joint gets its size from that one.
        for (int i = 0; i < N; ++i) {
            bool under = false;
            for (int j = 0; j < i; ++j) under |= up[i] == k[j];
            for (int a = 0; a < 3; ++a) object[k[i]].s[a] *= size, local[k[i]].s[a] *= under ? 1.f : size;
        }
        for (int i = 0; i < plan.children; ++i)
            if (kid[i] >= 0) for (float& s1 : local[kid[i]].s) s1 /= size;
    }
    for (int i = 0; i < N; ++i) {
        const Entry* parent = limp ? &last.up[i] : &object[up[i]];
        for (int j = 0; j < i; ++j) if (up[i] == k[j]) parent = &object[k[j]];   // hangs on another tail bone, already set
        setBone(local[k[i]], object[k[i]], *parent, out[i].q, out[i].t);
    }
    for (int i = 0; i < plan.children; ++i)
        if (kid[i] >= 0) setBone(local[kid[i]], object[kid[i]], object[slotOf(plan.childOf[i])], qOf(keep[i]), vOf(keep[i]));
    const float away = still ? 0.f : len(chain.p[N] - (in.hips.t + rot(in.hips.q, plan.shape.tip)));
    const V headward = rot(mul(in.hips.q, conj(plan.upright)), V{0, 0, 1});
    const double cost = nowMs() - t0;
    Hold h;
    tr.tipLocal = local[k[N - 1]];
    tr.swing = std::fmax(tr.swing, away), tr.lean = std::acos(std::fmax(-1.f, std::fmin(1.f, headward.z)));
    tr.yawLow = anew ? chain.yawNow : std::fmin(tr.yawLow, chain.yawNow), tr.yawHigh = anew ? chain.yawNow : std::fmax(tr.yawHigh, chain.yawNow);
    tr.costMs += cost, tr.costMost = std::fmax(tr.costMost, cost);
    tr.swung.fetch_add(1, std::memory_order_relaxed);
}

// Ears, mane and hair. They follow the head as the game posed it; everything under the head is made small afterwards in first person.
template <class SlotOf>
void hairs(Track& tr, const Plan& plan, Entry* local, Entry* object, const SlotOf& slotOf) {
    using namespace tail;
    const int head = slotOf(plan.head);
    if (head < 0 || tr.hairBusy.test_and_set(std::memory_order_acquire)) return;
    struct Free { std::atomic_flag& f; ~Free() { f.clear(std::memory_order_release); } } freeIt{tr.hairBusy};
    const double t0 = nowMs();
    Body body;
    {
        Hold h;
        body = tr.body;
        tr.body.freshHair = false;
    }
    if (body.freshHair || tr.hairOf != plan.skel) {
        for (hair::Chain& c : tr.lock) c.live = false;
        tr.hairOf = plan.skel, tr.hairTurned = body.turned, tr.hairSpeed = body.speed;
    }
    hair::Input in{};
    in.head = {norm(qOf(object[head])), vOf(object[head])}, in.upright = plan.hair.upright, in.limp = body.limp;
    in.dt = tr.hairAt > 0 ? float((t0 - tr.hairAt) / 1000) : 1.f, in.turn = float(body.turned - tr.hairTurned);
    const float c = std::cos(-body.facing), s = std::sin(-body.facing), share = body.car ? 0.25f : 1.f;
    auto turned = [&](V a) { return V{c * a.x - s * a.y, s * a.x + c * a.y, a.z}; };
    in.speedUp = turned(body.speed - tr.hairSpeed) * share;
    // On foot hardly any wind: with each step it would only add to the bobbing. In a fall and on a bike or a boat all of it.
    const float windShare = body.car ? 1.f : 0.22f + 0.78f * std::fmax(0.f, std::fmin(1.f, (len(body.speed) - 9) / 6));
    in.speed = body.indoors || body.limp ? V{0, 0, 0} : turned(body.speed) * windShare;
    tr.hairAt = t0, tr.hairTurned = body.turned, tr.hairSpeed = body.speed;
    const float to = body.indoors && !body.limp && g_foldEars.load(std::memory_order_relaxed) ? 1.f : 0.f, most = in.dt / kFold;
    tr.laidDown = body.freshHair || in.dt > 0.3f ? to : tr.laidDown + std::fmax(-most, std::fmin(most, to - tr.laidDown));
    const float share_ = tr.laidDown * tr.laidDown * (3 - 2 * tr.laidDown);
    float bent = 0;
    for (int i = 0; i < plan.hair.chains; ++i) {
        HairPlan::One one = plan.hair.one[i];
        one.shape = hair::laid(one.shape, share_);
        int k[2] = {-1, -1}, up[2] = {-1, -1};
        bool all = true;
        for (int j = 0; j < one.shape.n; ++j) all &= (k[j] = slotOf(one.joint[j])) >= 0 && (up[j] = slotOf(one.up[j])) >= 0;
        if (!all) continue;
        const bool ear = one.shape.kind == hair::kEar;
        auto part = [&](int what) { return float(std::max(kSetting[what].low, std::min(kSetting[what].high, g_set[plan.who][what].load(std::memory_order_relaxed)))) / 100; };
        in.loose = part(ear ? kEars : one.shape.kind == hair::kLock ? kFront : kHair), in.settle = part(ear ? kEarStop : kHairStop);
        in.bend = part(ear ? kEarBend : kHairBend), in.wind = part(ear ? kEarWind : kWind), in.bounce = part(ear ? kEarBounce : kBounce), in.stiff = part(ear ? kEarStiff : kHairStiff);
        const float often = part(kFlicks);
        in.flick = 0;
        if (often <= 0) tr.flickAt[i] = 0;
        if (ear && !body.limp && often > 0) {   // an ear flicks by itself every 4 to 12 seconds
            if (tr.flickAt[i] <= 0 || t0 >= tr.flickAt[i]) {
                if (tr.flickAt[i] > 0) in.flick = 1.0f;
                tr.dice ^= tr.dice << 13, tr.dice ^= tr.dice >> 17, tr.dice ^= tr.dice << 5;
                tr.flickAt[i] = t0 + (4000 + double(tr.dice % 8000)) / often;
            }
        }
        Place out[2];
        if (!tr.lock[i].step(one.shape, in, out)) continue;
        for (int j = 0; j < one.shape.n; ++j) setBone(local[k[j]], object[k[j]], object[up[j]], out[j].q, out[j].t);
        bent = std::fmax(bent, tr.lock[i].bent), tr.lock[i].bent = 0;
    }
    const double cost = nowMs() - t0;
    Hold h;
    tr.hairMs += cost, tr.hairMost = std::fmax(tr.hairMost, cost), tr.hairBent = std::fmax(tr.hairBent, bent), ++tr.hairPasses;
}

// The eyes: three bones that slide on the head for the lids, two that turn for the eyeballs. Written in every pass, also with everything at 0: the game may move these bones itself.
template <class SlotOf>
void lookAbout(Track& tr, const Plan& plan, Entry* local, Entry* object, const SlotOf& slotOf) {
    using namespace tail;
    const int head = slotOf(plan.head);
    int k[eyes::kBones], up[eyes::kBones];
    if (head < 0) return;
    for (int i = 0; i < eyes::kBones; ++i)
        if (k[i] = -1; plan.eyes.joint[i] >= 0 && ((k[i] = slotOf(plan.eyes.joint[i])) < 0 || (up[i] = slotOf(plan.eyes.up[i])) < 0)) return;
    if (tr.eyeBusy.test_and_set(std::memory_order_acquire)) return;
    struct Free { std::atomic_flag& f; ~Free() { f.clear(std::memory_order_release); } } freeIt{tr.eyeBusy};
    const double t0 = nowMs();
    Body body;
    { Hold h; body = tr.body; }
    if (tr.eyeOf != plan.skel) tr.eyeOf = plan.skel, tr.eyeTurned = body.turned, tr.lying = 0, tr.eye.dice ^= uint32_t(reinterpret_cast<uintptr_t>(plan.skel) >> 4) | 1u;
    const Q skull = norm(qOf(object[head])), turn = norm(mul(skull, conj(plan.skull)));   // from the file's axes to where the head is now
    eyes::Input in{};
    in.dt = tr.eyeAt > 0 ? float((t0 - tr.eyeAt) / 1000) : 0.f, in.turn = float(body.turned - tr.eyeTurned);
    if (std::fabs(in.turn) > kCut) in.turn = 0;   // put there, not turned
    tr.eyeAt = t0, tr.eyeTurned = body.turned;
    // Asleep: the head has been lying down for a while and nothing goes on.
    const bool flat = rot(turn, V{0, 0, 1}).z < 0.25f && !body.limp && !body.car && !body.water && !body.handsBusy && len(body.speed) < 0.2f;
    tr.lying = flat ? std::fmin(60.f, tr.lying + std::fmin(in.dt, 0.25f)) : 0.f;
    in.shut = g_eyeShut.load(std::memory_order_relaxed) && (body.limp || tr.lying > 4);
    auto part = [&](int what) { return float(std::max(kEyeSetting[what].low, std::min(kEyeSetting[what].high, g_eye[plan.who][what].load(std::memory_order_relaxed)))) / 100; };
    in.blinks = part(kBlinks), in.quick = part(kBlinkSpeed), in.side = part(kLookSide) * 100 / 57.29578f, in.high = part(kLookHigh) * 100 / 57.29578f, in.speed = part(kLookSpeed), in.often = part(kLookOften);
    in.turns = part(kLookTurn), in.along = part(kLidsAlong), in.droop = part(kDroop), in.hold = g_eyeHold[plan.who].load(std::memory_order_relaxed);
    // What the game's own look bones say. The target is followed; gone for a moment only, the eyes wait for it.
    Track::Gaze see{};
    const V ahead = rot(turn, V{0, -1, 0});
    auto sideOf = [](V d) { return std::atan2(-d.x, d.y); };
    auto upOf = [](V d) { return std::asin(std::fmax(-1.f, std::fmin(1.f, d.z))); };
    see.headX = sideOf(ahead) * 57.3f, see.headY = upOf(ahead) * 57.3f;
    const bool follow = g_eyeFollow.load(std::memory_order_relaxed) != 0 && !body.limp;
    for (int i : {0, 1, 2}) {
        const int f = slotOf(plan.focus[i]);
        if (f < 0) continue;
        see.there[i] = true;
        V d = rot(norm(qOf(object[f])), V{0, 1, 0});
        bool says = std::fabs(d.x) > 0.02f || std::fabs(d.z) > 0.02f;
        if (i == 2) {
            d = vOf(object[f]) - vOf(object[head]);
            const float l = len(d);
            says = len(vOf(object[f])) > 0.05f && l > 0.25f && l < 200, see.far_ = l, d = d * (1 / std::fmax(l, 0.01f));
        }
        if (!ok(d)) continue;
        see.says[i] = says, see.x[i] = sideOf(d) * 57.3f, see.y[i] = upOf(d) * 57.3f;
        if (i < 2) continue;
        tr.targetFor = std::fmin(9.f, tr.targetFor + std::fmax(in.dt, 0.f));
        if (!says) continue;
        const V own = rot(conj(turn), d);   // against the head, in the file's axes: it looks along -y, x is its left
        if (own.y > 0.2f) continue;         // behind the head: no eye gets there
        tr.targetFor = 0, tr.targetX = std::atan2(own.x, -own.y), tr.targetY = std::asin(std::fmax(-1.f, std::fmin(1.f, own.z)));
    }
    if (follow && tr.targetFor < 0.3f) {
        in.given = see.follows = true, in.givenX = tr.targetX, in.givenY = tr.targetY;
        see.eyeX = in.givenX * 57.3f, see.eyeY = in.givenY * 57.3f;
    }
    const eyes::Table& t = plan.eyes.of;
    V off[3];
    Q ball;
    tr.eye.step(t, in, off, ball);
    for (int i = 0; i < 3; ++i) if (!ok(off[i]) || !std::isfinite(ball.w)) return tr.eye = eyes::Eyes{}, void();
    for (int i = 0; i < eyes::kBones; ++i)
        if (k[i] >= 0) setBone(local[k[i]], object[k[i]], object[up[i]], norm(mul(turn, i < 3 ? plan.eyes.q[i] : mul(ball, plan.eyes.q[i]))), vOf(object[head]) + rot(turn, i < 3 ? t.place[i] + off[i] : t.place[i]));
    Hold h;
    for (int i = 0; i < eyes::kBones; ++i) if (k[i] >= 0) tr.eyeLocal[i] = local[k[i]];
    tr.gaze = see;
    ++tr.eyePasses;
}

// Eating and drinking: a hand at the game's mouth is taken on to the avatar's.
template <class SlotOf>
void hands(Track& tr, const Plan& plan, Entry* local, Entry* object, const SlotOf& slotOf) {
    using namespace tail;
    const int head = slotOf(plan.head);
    if (head < 0 || tr.armBusy.test_and_set(std::memory_order_acquire)) return;
    struct Free { std::atomic_flag& f; ~Free() { f.clear(std::memory_order_release); } } freeIt{tr.armBusy};
    const double t0 = nowMs();
    bool busy;
    { Hold h; busy = tr.body.handsBusy || tr.body.limp; }
    const float dt = tr.armAt > 0 ? std::fmin(1.f, float((t0 - tr.armAt) / 1000)) : 1.f, most = dt / arm::kEase;
    tr.armAt = t0, tr.armFree += std::fmax(-most, std::fmin(most, (busy ? 0.f : 1.f) - tr.armFree));
    const Q turn = norm(mul(qOf(object[head]), conj(plan.skull)));   // from the file's axes to where the head is now
    const V by = rot(turn, V{0, -float(std::max(0, std::min(12, g_reachOut.load(std::memory_order_relaxed)))) / 100, float(std::max(0, std::min(8, g_reachUp.load(std::memory_order_relaxed)))) / 100});
    V wrist[2]{};
    float added[2]{};
    for (int w = 0; w < 2; ++w) {
        const ArmPlan& a = plan.arm[w];
        int k[3], up[3];
        bool all = a.there;
        for (int i = 0; all && i < 3; ++i) all = (k[i] = slotOf(a.joint[i])) >= 0 && (up[i] = slotOf(a.up[i])) >= 0;
        if (!all) continue;
        const V s = vOf(object[k[0]]), e = vOf(object[k[1]]), hand = vOf(object[k[2]]);
        wrist[w] = rot(conj(turn), hand - vOf(object[head]));
        const float part = arm::share(wrist[w]) * arm::smooth(tr.armFree);
        arm::Bend b;
        if (!ok(wrist[w]) || part <= 0.001f || !arm::reach(s, e, hand, by * part, b)) continue;
        added[w] = part;
        const V from[3] = {s, e, hand}, to[3] = {s, b.elbow, b.hand};
        const Q by_[3] = {b.upper, b.lower, {0, 0, 0, 1}};
        for (int i = 0; i < a.count; ++i) {
            const int n = slotOf(a.below[i]), j = a.with[i];
            if (n < 0) continue;
            const Q q = norm(mul(by_[j], qOf(object[n])));
            const V t = to[j] + rot(by_[j], vOf(object[n]) - from[j]);
            object[n].q[0] = q.x, object[n].q[1] = q.y, object[n].q[2] = q.z, object[n].q[3] = q.w;
            object[n].t[0] = t.x, object[n].t[1] = t.y, object[n].t[2] = t.z;
        }
        for (int i = 0; i < 3; ++i) setBone(local[k[i]], object[k[i]], object[up[i]], qOf(object[k[i]]), vOf(object[k[i]]));
    }
    Hold h;
    for (int w = 0; w < 2; ++w) tr.wrist[w] = wrist[w], tr.reached[w] = added[w], tr.reachedMost = std::fmax(tr.reachedMost, added[w]);
}

// The phone is out: where both wrists are against the head, so the script can tell a call (at the ear) from reading. Changes nothing.
template <class SlotOf>
void phoneHands(Track& tr, const Plan& plan, const Entry* object, const SlotOf& slotOf) {
    using namespace tail;
    const int head = slotOf(plan.head);
    if (head < 0) return;
    const Q back = conj(norm(mul(qOf(object[head]), conj(plan.skull))));
    V at[2]{{9, 9, 9}, {9, 9, 9}};
    for (int w = 0; w < 2; ++w)
        if (const int k = plan.arm[w].there ? slotOf(plan.arm[w].joint[2]) : -1; k >= 0) at[w] = rot(back, vOf(object[k]) - vOf(object[head]));
    if (!ok(at[0]) || !ok(at[1])) return;
    Hold h;
    tr.phoneHand[0] = at[0], tr.phoneHand[1] = at[1], ++tr.phoneSeen;
}

void work(Track& tr, const Plan& plan, uint8_t* skel) {
    uint8_t* buf = *reinterpret_cast<uint8_t**>(skel);
    const int posed = *reinterpret_cast<int*>(skel + 0x1D8);
    if (!buf || posed <= 0 || posed > kMaxBones || *reinterpret_cast<int*>(skel + 0x1D4) != plan.bones || *reinterpret_cast<const uint8_t**>(skel + 0x18) != plan.part) return;
    auto* local = reinterpret_cast<Entry*>(buf);
    Entry* object = local + posed + 1;
    const auto* slot = reinterpret_cast<const int16_t*>(buf + size_t(2 * posed + 1) * 48);
    auto slotOf = [&](int bone) { return bone < 0 || bone >= plan.bones || slot[bone] >= posed ? -1 : int(slot[bone]); };

    if (plan.tail) swing(tr, plan, local, object, slotOf);
    if (plan.hair.chains) hairs(tr, plan, local, object, slotOf);
    if (plan.eyes.there) {
        const bool log = g_log.load(std::memory_order_relaxed) != 0;
        const double t0 = log ? nowMs() : 0;
        lookAbout(tr, plan, local, object, slotOf);
        if (log) {
            const double eyeMs = nowMs() - t0;
            Hold h;
            tr.eyeMs += eyeMs, tr.eyeMost = std::fmax(tr.eyeMost, eyeMs), ++tr.eyeCount;
        }
    }
    const float size = g_size.load(std::memory_order_relaxed);
    // in first person the camera sits in the head and there is no mouth to see: the hand stays where the game has it
    if (g_phoneOut.load(std::memory_order_relaxed) && g_headOf.load(std::memory_order_relaxed) == skel) phoneHands(tr, plan, object, slotOf);
    if (g_reachOn.load(std::memory_order_relaxed) && !(size < 1.f && g_headOf.load(std::memory_order_relaxed) == skel)) hands(tr, plan, local, object, slotOf);
    if (!(size < 1.f) || g_headOf.load(std::memory_order_relaxed) != skel) return;
    const int h = slotOf(plan.head);
    if (h < 0) return;
    // The head's own entry gets smaller; the bones under it move to it and shrink with it, as if the game had posed them so.
    const float at[3] = {object[h].t[0], object[h].t[1], object[h].t[2]};
    if (!finite3(at)) return;
    for (int a = 0; a < 3; ++a) local[h].s[a] *= size, object[h].s[a] *= size;
    for (int i = 0; i < plan.under; ++i) {
        const int k = slotOf(plan.below[i]);
        if (k < 0) continue;
        for (int a = 0; a < 3; ++a) object[k].t[a] = at[a] + (object[k].t[a] - at[a]) * size, object[k].s[a] *= size;
    }
    g_applied.fetch_add(1, std::memory_order_relaxed);
}

// Fetching the list of all people costs 16 to 32 ms (measured in game), so it is only fetched when a body with our tail is posed that
// nobody watches yet. The pose threads know bodies by their skeleton's first part; the script answers once for each whether it has the tail.
struct Known { std::atomic<const uint8_t*> part{nullptr}; std::atomic<int> tail{0}; };
Known g_known[256];
std::atomic<const uint8_t*> g_ask[8];
std::atomic<const uint8_t*> g_stranger{nullptr};   // the skeleton of such a body
std::atomic<const uint8_t*> g_leave[16];            // looked for, but no Jason and no Lucia: left alone for a while
int placeOf(const uint8_t* part) { return int((reinterpret_cast<uintptr_t>(part) >> 4) * 0x9E3779B1u >> 7 & 255); }

bool copyFrom(void* to, const void* from, size_t n);

void meet(const uint8_t* skel) {      // a posed body that isn't watched; no lock, a few reads
    const uint8_t* part = nullptr;
    if (!copyFrom(&part, skel + 0x18, 8) || !part) return;
    const int at = placeOf(part);
    for (int i = 0; i < 4; ++i) {
        const Known& k = g_known[(at + i) & 255];
        if (k.part.load(std::memory_order_acquire) != part) continue;
        if (!k.tail.load(std::memory_order_relaxed) || g_stranger.load(std::memory_order_relaxed)) return;
        for (const auto& l : g_leave) if (l.load(std::memory_order_relaxed) == skel) return;
        g_stranger.store(skel, std::memory_order_relaxed);
        return;
    }
    for (auto& a : g_ask) {
        const uint8_t* none = nullptr;
        if (a.load(std::memory_order_relaxed) == part || a.compare_exchange_strong(none, part)) return;
    }
}

void onPosed(uint8_t* skel, float*, uint8_t*) {
    if (g_dead.load(std::memory_order_relaxed)) return;
    for (Track& tr : g_track) {
        const Plan* plan = tr.plan.load(std::memory_order_acquire);
        if (!plan || plan->skel != skel) continue;
        tr.passes.fetch_add(1, std::memory_order_relaxed);
        __try {
            work(tr, *plan, skel);
        } __except (EXCEPTION_EXECUTE_HANDLER) {
            g_dead.store(true);
        }
        return;
    }
    meet(skel);
}

// ---- the script ------------------------------------------------------------------------------
void say(const char* f, ...) {
    if (!g_log.load(std::memory_order_relaxed) && strncmp(f, "off:", 4)) return;
    char line[900];
    int n = snprintf(line, sizeof line, "[VicePhysics] ");
    va_list a;
    va_start(a, f);
    vsnprintf(line + n, sizeof line - n, f, a);
    va_end(a);
    logLine(line);
}

// Reads the game's own live memory. ViceHook's memRead asks Windows about the pages every time, which cost milliseconds a frame;
// this just reads, and a place that is gone gives false.
bool copyFrom(void* to, const void* from, size_t n) {
    if (reinterpret_cast<uintptr_t>(from) < 0x10000) return false;
    __try {
        memcpy(to, from, n);
        return true;
    } __except (GetExceptionCode() == EXCEPTION_ACCESS_VIOLATION ? EXCEPTION_EXECUTE_HANDLER : EXCEPTION_CONTINUE_SEARCH) {
        return false;
    }
}
template <class T> bool rd(const void* a, T& v) { return copyFrom(&v, a, sizeof v); }

const uint8_t* skeletonOf(const Ped& ped) {
    __try {
        void* e = reinterpret_cast<void* (*)(const void*)>(g_base + kEntityRef)(&ped);
        return e ? static_cast<const uint8_t*>(reinterpret_cast<void* (*)(void*)>(g_base + kSkeletonOf)(e)) : nullptr;
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        return nullptr;
    }
}

#ifdef HAIR_TEST
bool hairOn() { return true; }        // the tests build a body from the table itself
#else
bool hairOn() { return hair::kReal; }
#endif
uint8_t g_records[kMaxBones * 0x50];
int16_t g_parents[kMaxBones];

// The skeleton's bones as the pose threads need them; false when anything about it looks wrong. Every table is read in one go.
bool makePlan(const uint8_t* skel, Plan& p, int who) {
    memset(&p, 0, sizeof p);
    p.who = who;
    uint8_t state[0x1E0];
    if (!copyFrom(state, skel, sizeof state)) return false;
    auto num = [&](int at) { int v; memcpy(&v, state + at, 4); return v; };
    auto ptr = [&](int at) { const uint8_t* v; memcpy(&v, state + at, 8); return v; };
    p.bones = num(0x1D4);
    const int first = num(0x1D0), parts = num(0x14);
    if (p.bones < 50 || p.bones > kMaxBones || first < 1 || first > p.bones || parts < 1 || parts > 40) return false;
    int n = 0;
    for (int i = 0; i < parts && n < p.bones; ++i) {
        uint8_t part[0x70];
        if (!copyFrom(part, ptr(0x18 + 8 * i), sizeof part)) return false;
        uint16_t count;
        const uint8_t *records, *ups;
        memcpy(&count, part + 0x6C, 2), memcpy(&records, part + 0x28, 8), memcpy(&ups, part + 0x40, 8);
        if (!count) continue;
        if (n + count > p.bones || !copyFrom(g_records + size_t(n) * 0x50, records, size_t(count) * 0x50)) return false;
        if (i == 0 && (count != first || !copyFrom(g_parents, ups, size_t(first) * 2))) return false;
        n += count;
    }
    if (n != p.bones || (first < p.bones && !copyFrom(g_parents + first, ptr(0x198), size_t(p.bones - first) * 2))) return false;
    for (int i = 0; i < p.bones; ++i)
        if (g_parents[i] >= i || g_parents[i] < -1) return false;  // parents come first
    // The body's bones are the first part's; a bone's tag is in its record.
    auto find = [&](int tag) {
        for (int i = 0; i < first; ++i) {
            uint16_t t;
            memcpy(&t, g_records + size_t(i) * 0x50 + 0x4A, 2);
            if (t == tag) return i;
        }
        return -1;
    };
    p.skel = skel, p.part = ptr(0x18);
    p.head = find(kHeadTag), p.pelvis = find(kPelvisTag);
    if (p.head <= 0 || p.pelvis < 0) return false;
    bool in[kMaxBones] = {};
    in[p.head] = true;
    for (int i = p.head + 1; i < p.bones; ++i)
        if (g_parents[i] >= 0 && in[g_parents[i]]) {
            if (p.under == kMaxUnder) return false;
            in[i] = true;
            p.below[p.under++] = int16_t(i);
        }

    using namespace tail;
    auto rest = [&](int bone) {
        Place at{{0, 0, 0, 1}, {0, 0, 0}};
        for (int b = bone; b >= 0; b = g_parents[b]) {
            float f[12];
            memcpy(f, g_records + size_t(b) * 0x50, 48);
            const Q q{f[0], f[1], f[2], f[3]};
            at.t = V{f[4], f[5], f[6]} + rot(q, V{at.t.x * f[8], at.t.y * f[9], at.t.z * f[10]});
            at.q = norm(mul(q, at.q));
        }
        return at;
    };
    // Ears, mane and hair: only where the model's bones really stand there.
    const Place skull = rest(p.head);
    p.hair.upright = p.skull = skull.q;
    for (int w = 0; w < 2; ++w) {
        ArmPlan& a = p.arm[w];
        a.there = true;
        for (int i = 0; i < 3; ++i) {
            const int b = find(kArmTag[w][i]);
            if (b < 0 || g_parents[b] < 0 || (i && g_parents[b] != a.joint[i - 1])) { a.there = false; break; }
            a.joint[i] = int16_t(b), a.up[i] = g_parents[b];
        }
        if (!a.there) continue;
        static int8_t with[kMaxBones];
        memset(with, -1, sizeof with);
        for (int i = a.joint[0]; i < p.bones; ++i) {
            const int up = g_parents[i];
            with[i] = i == a.joint[0] ? 0 : i == a.joint[1] ? 1 : i == a.joint[2] ? 2 : up >= 0 ? with[up] : int8_t(-1);
            if (with[i] < 0) continue;
            if (a.count == kMaxUnder) { a.there = false; break; }
            a.below[a.count] = int16_t(i), a.with[a.count++] = uint8_t(with[i]);
        }
    }
    // The character's own file first; the built-in numbers for bones it didn't place.
    const character::Own& own = g_own[who];
    for (int k = 0; k < own.parts + hair::kChains && p.hair.chains < hair::kChains; ++k) {
        const hair::Table& t = k < own.parts ? own.part[k] : hair::kTable[who][k - own.parts];
        if (!hairOn() || !t.n) continue;
        HairPlan::One one{};
        one.shape.kind = t.kind, one.shape.n = t.n, one.shape.own = t.kind == hair::kEar || t.kind == hair::kSide ? (t.tip.x > 0 ? 1.f : -1.f) : 0.f, one.shape.tip = rot(conj(skull.q), t.tip);
        bool here = true;
        for (int i = 0; here && i < t.n; ++i) {
            const int b = find(t.tag[i]);
            here = b >= 0 && g_parents[b] >= 0;
            if (!here) break;
            const Place at = rest(b);
            here = len(at.t - skull.t - t.place[i]) < 0.01f;
            for (int c = 0; c < p.hair.chains; ++c)
                for (int j = 0; j < p.hair.one[c].shape.n; ++j) here &= p.hair.one[c].joint[j] != b;
            one.joint[i] = int16_t(b), one.up[i] = g_parents[b], one.shape.joint[i] = {norm(mul(conj(skull.q), at.q)), rot(conj(skull.q), at.t - skull.t)};
        }
        if (!here) continue;
        const V middle = (t.place[0] + t.tip) * 0.5f, in_{-middle.x, -middle.y, 0};
        one.shape.inward = rot(conj(skull.q), in_ * (1 / std::fmax(len(in_), 0.01f)));
        const V way = t.tip - t.place[0], under{0, 0, -1};
        one.shape.below = rot(conj(skull.q), under), one.shape.aside = rot(conj(skull.q), V{way.x < 0 ? -1.f : 1.f, 0, 0});
        one.shape.down = t.down / 57.29578f, one.shape.side = t.side / 57.29578f;
        {   // ears go straight back, hair straight down
            const bool ear = t.kind == hair::kEar;
            V axis = ear ? V{-1, 0, 0} : cross(way, under);
            axis = rot(conj(skull.q), axis * (1 / std::fmax(len(axis), 1e-4f)));
            const float half = (ear ? hair::kFoldEar : hair::kFoldHair) / 57.29578f / float(t.n) / 2, sh = std::sin(half);
            one.shape.fold = {axis.x * sh, axis.y * sh, axis.z * sh, std::cos(half)};
        }
        p.hair.one[p.hair.chains++] = one;
    }

    for (int i = 0; i < 3; ++i) p.focus[i] = int16_t(find(kFocusTag[i]));
    // The eyes: every bone they are made of where the model has it, or none. The character's own lines first.
    p.eyes.of = own.eyes ? own.eye : eyes::kTable[who];
    int eyeBones = 0;
    bool eyesFit = true;
    for (int i = 0; i < eyes::kBones; ++i) {
        p.eyes.joint[i] = p.eyes.up[i] = -1;
        if (!p.eyes.of.tag[i]) continue;
        const int b = find(p.eyes.of.tag[i]);
        if (b < 0 || g_parents[b] < 0) { eyesFit = false; break; }
        const Place at = rest(b);
        eyesFit &= len(at.t - skull.t - p.eyes.of.place[i]) < 0.01f;
        for (int c = 0; c < p.hair.chains; ++c)
            for (int j = 0; j < p.hair.one[c].shape.n; ++j) eyesFit &= p.hair.one[c].joint[j] != b;
        p.eyes.joint[i] = int16_t(b), p.eyes.up[i] = g_parents[b], p.eyes.q[i] = at.q, ++eyeBones;
    }
    p.eyes.there = eyesFit && eyeBones > 0;

    // The tail's shape: its bones' rest places against the hips.
    const Place hips = rest(p.pelvis);
    p.upright = hips.q;
    p.tail = true;
    for (int i = 0; i < N; ++i) {
        const int b = find(kTailTag[i]);
        if (b < 0 || g_parents[b] < 0) return p.tail = false, true;
        p.joint[i] = int16_t(b), p.up[i] = g_parents[b];
        const Place at = rest(b);
        p.shape.joint[i] = {norm(mul(conj(hips.q), at.q)), rot(conj(hips.q), at.t - hips.t)};
    }
    p.shape.tip = p.shape.joint[N - 1].t * 2.f - p.shape.joint[N - 2].t;
    // the ground at the feet's joints; feet not found: no ground (a wrong one at hip height threw the tail up in every step)
    p.shape.ground = -100;
    if (const int l = find(0xB18E), r = find(0x836E); l >= 0 && r >= 0) {
        const float z = std::fmin(rest(l).t.z, rest(r).t.z);
        if (z < hips.t.z - 0.5f) p.shape.ground = z - 0.05f;
    }
    const V root0 = rest(p.joint[0]).t - hips.t, end0 = rest(p.joint[N - 1]).t - hips.t;
    const bool ownTail = own.tail && len(root0 - own.first) < 0.01f && len(end0 - own.last) < 0.01f;
    p.tail = looksLikeTail(p.shape, ownTail);
    {
        const V root = rest(p.joint[0]).t, end = rest(p.joint[N - 1]).t;
        V ahead{root.x - end.x, root.y - end.y, 0};   // away from the tail, level; which way the model file looks doesn't matter
        ahead = ahead * (1 / std::fmax(len(ahead), 0.05f));
        p.inside = rot(conj(hips.q), root + ahead * (ownTail ? own.ahead : kInside[who][0]) + V{0, 0, ownTail ? own.up : kInside[who][1]} - hips.t);
    }
    for (int i = 0; p.tail && i < first; ++i) {
        int on = -1;
        bool ours = false;
        for (int j = 0; j < N; ++j) ours |= p.joint[j] == i, on = g_parents[i] == p.joint[j] ? p.joint[j] : on;
        if (on < 0 || ours) continue;
        if (p.children == 16) return p.tail = false, true;
        p.child[p.children] = int16_t(i), p.childOf[p.children++] = int16_t(on);
    }
    return true;
}

// The files beside ViceHook's log, in the mods folder. Read once, before the first body is looked at.
void readCharacters() {
    char path[600] = "";
    const int n = getLogPath(path, sizeof path - 40);
    char* cut = n > 0 && n < int(sizeof path) - 40 ? strrchr(path, '\\') : nullptr;
    if (!cut) return;
    for (int who = 0; who < 2; ++who) {
        snprintf(cut + 1, 40, "VicePhysics\\%s.txt", who ? "lucia" : "jason");
        wchar_t wide[600];
        if (!MultiByteToWideChar(CP_UTF8, 0, path, -1, wide, 600)) continue;
        const HANDLE f = CreateFileW(wide, GENERIC_READ, FILE_SHARE_READ, nullptr, OPEN_EXISTING, 0, nullptr);
        if (f == INVALID_HANDLE_VALUE) continue;
        static char text[8193];
        DWORD got = 0;
        const bool good = ReadFile(f, text, sizeof text - 1, &got, nullptr) != FALSE;
        CloseHandle(f);
        text[good ? got : 0] = 0;
        g_own[who] = character::read(text);
        say("%s's own file: %s, %d parts of ears and hair, %s%s", who ? "Lucia" : "Jason", g_own[who].tail ? "a tail" : "no tail", g_own[who].parts, g_own[who].eyes ? "eyes" : "no eyes", g_own[who].bad ? "; some lines make no sense and were left out" : "");
    }
}

void sayBones(const Plan& p, double took, const char* who) {
    say("%s: %d bones, %d under the head, read in %.1f ms", who, p.bones, p.under, took);
    if (p.hair.chains) say("ears and hair found: %d chains", p.hair.chains);
    else say("no moving ears or hair on this model");
    say(p.eyes.there ? "eyes found" : "no moving eyes on this model");
    if (!p.tail) return say("no tail on this character: its hip bones are where the game has them");
    char line[300] = "";
    for (int i = 0; i < tail::N; ++i) {
        const tail::V a = p.shape.joint[i].t, b = i + 1 < tail::N ? p.shape.joint[i + 1].t : p.shape.tip;
        const size_t n = strlen(line);
        snprintf(line + n, sizeof line - n, " %.0f", tail::len(b - a) * 100);
    }
    say("tail found: pieces of%s cm, tip %.2f m from the hips, %d bones kept in place, ground at %.2f m", line, tail::len(p.shape.tip), p.children, p.shape.ground);
}

// Where the game's glasses bones sit on this character, against the head's joint (for the model's glasses).
void sayGlasses(const Plan& p, int first) {
    auto place = [&](int bone) {
        tail::V t{0, 0, 0};
        for (int b = bone; b >= 0; b = g_parents[b]) {
            float f[12];
            memcpy(f, g_records + size_t(b) * 0x50, 48);
            t = tail::V{f[4], f[5], f[6]} + tail::rot(tail::Q{f[0], f[1], f[2], f[3]}, tail::V{t.x * f[8], t.y * f[9], t.z * f[10]});
        }
        return t;
    };
    const tail::V head = place(p.head);
    char line[500] = "";
    int root = -1;
    for (int i = 0; i < first; ++i) {
        uint16_t t;
        memcpy(&t, g_records + size_t(i) * 0x50 + 0x4A, 2);
        if (t == 0x5576) root = i;
        if (t != 0x5576 && t != 0x3548 && t != 0x2A56 && !(root >= 0 && g_parents[i] == root)) continue;
        const tail::V d = place(i) - head;
        const size_t n = strlen(line);
        snprintf(line + n, sizeof line - n, " %04X%s %.1f (%.1f %.1f %.1f)", t, t == 0x5576 ? " root" : t == 0x3548 ? " glasses" : t == 0x2A56 ? " loc" : "", tail::len(d) * 100, d.x * 100, d.y * 100, d.z * 100);
    }
    say("glasses bones at rest, cm from the head's joint:%s", *line ? line : " none");
}

float apart(const Vector3& a, const Vector3& b) {
    return std::sqrt((a.x - b.x) * (a.x - b.x) + (a.y - b.y) * (a.y - b.y) + (a.z - b.z) * (a.z - b.z));
}

// How far the camera is from the head's path. The camera and the head we can read belong to different moments of the frame: in a car
// at 15 m/s and 17 pictures a second that alone is 0.9 m. So the camera is compared with the whole way the head goes from one and a
// half frames before to one and a half after, along its last step. Only that way counts: a view from behind and above stays far.
float fromPath(const Vector3& cam, const Vector3& head, const Vector3& last) {
    const Vector3 step{head.x - last.x, head.y - last.y, head.z - last.z};
    const float l2 = step.x * step.x + step.y * step.y + step.z * step.z;
    if (l2 < 1e-6f || l2 > kJump * kJump) return apart(cam, head);
    float k = ((cam.x - head.x) * step.x + (cam.y - head.y) * step.y + (cam.z - head.z) * step.z) / l2;
    k = std::fmax(-1.5f, std::fmin(1.5f, k));
    return apart(cam, Vector3{head.x + step.x * k, head.y + step.y * k, head.z + step.z * k});
}

bool checkGame() {
    if (getGameVersion() != kBuild) return say("off: this is not game build 1.0.2.1"), false;
    g_base = static_cast<uint8_t*>(getGameBase());
    if (!g_base) return say("off: no game image"), false;
    for (const Sig& s : kSigs) {
        uint8_t now[40] = {};
        if (!memRead(g_base + s.rva, now, size_t(s.n)) || memcmp(now, s.b, size_t(s.n)))
            return say("off: the game's code for '%s' is not what 1.0.2.1 has (another mod?)", s.what), false;
    }
    return true;
}

bool putHook() {
    if (!g_stub) g_stub = makeStub();
    if (!g_stub) return false;
    InterlockedExchangePointer(const_cast<void**>(&g_stub->cb), reinterpret_cast<void*>(&onPosed));
    void* unused = nullptr;
    g_hook = hookInstall(g_self, g_base + kAfterPose, g_stub->code, &unused, kSigs[1].b, kSigs[1].n);
    return g_hook > 0;
}

// Before the plugin goes (Insert): our hook comes off, then no game thread may still be in our code.
void onUnload() {
    for (Track& tr : g_track) tr.plan.store(nullptr);
    if (g_hook) hookRemove(g_hook), g_hook = 0;
    if (!g_stub) return;
    InterlockedExchangePointer(const_cast<void**>(&g_stub->cb), nullptr);
    const ULONGLONG until = GetTickCount64() + 200;  // a pass takes microseconds
    while (g_stub->busy > 0 && GetTickCount64() < until) YieldProcessor();
    say("unloaded%s", g_stub->busy > 0 ? " (a game thread was still inside)" : "");
}

const char* whoIs(uint32_t model) { return model == kJason ? "Jason" : model == kLucia ? "Lucia" : "another character"; }

// The body goes: no pose thread uses it from here on, and what it did is written down once.
void drop(Track& tr) {
    tr.plan.store(nullptr);
    if (!tr.used) return;
    if (tr.wasTail) {
        float far_, low, high;
        { Hold h; far_ = tr.swing, low = tr.yawLow, high = tr.yawHigh; }
        static int told = 0;
        if (told++ < 80)
            say("%s in the scene is gone after %.1f s: tail moved in %u of %u passes, tip up to %.2f m from rest; the body turned %.0f degrees, its pose %.0f", whoIs(tr.model),
                (nowMs() - tr.since) / 1000, tr.swung.load(), tr.passes.load(), far_, (tr.turnHigh - tr.turnLow) * 57.3, (high - low) * 57.3f);
    }
    tr.used = false, tr.ped = Ped{}, tr.skel = nullptr;
}

void take(Track& tr, const Ped& ped, uint32_t model) {
    tr.plan.store(nullptr);
    tr.ped = ped, tr.model = model, tr.used = true, tr.skel = nullptr, tr.bones = 0;
    tr.wasTail = tr.haveFacing = tr.ragdoll = tr.swims = false;
    tr.turned = tr.turnLow = tr.turnHigh = tr.ragSum = 0, tr.ragMost = 0, tr.ragTicks = 0, tr.since = nowMs();
    tr.passes.store(0), tr.swung.store(0), tr.newTail.store(true);
    Hold h;
    tr.body = Body{}, tr.last.good = false, tr.swing = tr.yawLow = tr.yawHigh = 0, tr.costMs = tr.costMost = 0;
}

// The skeleton as it is now; a new plan when it is another one. MAYREAD: reading the tables costs a millisecond or more, so one body a frame.
bool follow(Track& tr, const uint8_t* now, bool mayRead, const char* who) {
    int n = 0;
    const uint8_t* part = nullptr;
    if (!now || !rd(now + 0x1D4, n) || !rd(now + 0x18, part)) {
        tr.plan.store(nullptr);
        tr.skel = nullptr;
        return false;
    }
    if (now == tr.skel && n == tr.bones && part == tr.part) return true;
    tr.plan.store(nullptr);
    if (!mayRead) return false;
    Plan& p = tr.plans[tr.planAt = (tr.planAt + 1) % 4];
    const double p0 = nowMs();
    tr.model = ENTITY::GET_ENTITY_MODEL(tr.ped);   // the played one can become another character under the same handle
    if (!makePlan(now, p, tr.model == kLucia ? 1 : 0)) {
        tr.skel = nullptr;
        return false;
    }
    const double took = nowMs() - p0;
    // a change of clothes or weapon keeps the swing; another shape or a new skeleton starts it anew
    if (!p.tail || !tr.wasTail || now != tr.skel || memcmp(&p.shape, &tr.shown, sizeof tr.shown)) tr.newTail.store(true);
    tr.wasTail = p.tail, tr.shown = p.shape;
    tr.skel = now, tr.bones = n, tr.part = part;
    { Hold h; tr.last.good = false; }
    tr.plan.store(&p, std::memory_order_release);
    static int told = 0;
    if (told++ < 200) sayBones(p, took, who);
    static uint32_t glasses[4];
    for (uint32_t& g : glasses) {
        if (g == tr.model) break;
        if (g) continue;
        g = tr.model;
        int first = 0;
        if (rd(now + 0x1D0, first) && first > 0 && first <= p.bones) sayGlasses(p, first);
        break;
    }
    return true;
}

// Is this a car, a plane or a helicopter? Boats, bikes, quads, jetskis and whatever the game can't name keep the tail in the open.
// These calls take the game's 64-bit model key, not the short number; only the low byte of an answer counts.
enum Seat { kOpen, kClosed, kBoat, kBike };
Seat seatOf(const Ped& ped) {
    struct Kind { uint64_t key; Seat seat; };
    static Kind known[64];
    static int count = 0;
    const Entity v = PED::GET_VEHICLE_PED_IS_USING(ped, FALSE);
    if (!v.valid() || !ENTITY::DOES_ENTITY_EXIST(v)) return kOpen;
    const uint64_t key = vh::invoke<uint64_t>(0x6DEF2C9A2589560Cull, v);
    if (!key) return kOpen;
    for (int i = 0; i < count; ++i) if (known[i].key == key) return known[i].seat;
    constexpr uint64_t id[] = {0x53852E42645E00E9ull, 0x535078529427C5E3ull, 0x6241EB3F464A92E9ull, 0xA48BC4EA86630383ull, 0xB9874E62FB539C94ull, 0xEAFCEB0E8164EABFull};
    static const char* const name[] = {"car", "plane", "helicopter", "boat", "jetski", "quad"};
    bool is[6];
    char line[120] = "";
    for (int i = 0; i < 6; ++i) {
        const bool can = nativeExists(id[i]) != FALSE;
        is[i] = can && (vh::invoke<uint64_t>(id[i], key) & 0xFF) != 0;
        const size_t n = strlen(line);
        if (!can || is[i]) snprintf(line + n, sizeof line - n, " %s%s", name[i], can ? "" : "(no such check)");
    }
    const bool bike = (PED::IS_PED_ON_ANY_BIKE(ped) & 0xFF) != 0, closed = (is[0] || is[1] || is[2]) && !is[3] && !is[4] && !is[5] && !bike;
    const Seat seat = closed ? kClosed : is[3] || is[4] ? kBoat : is[5] || bike ? kBike : kOpen;
    if (count == 64) count = 0;
    known[count++] = {key, seat};
    say("vehicle %016llX:%s%s - tail %s", static_cast<unsigned long long>(key), *line ? line : " none of the known kinds", bike ? " bike" : "", closed ? "hidden in it" : seat == kBoat ? "stays, a boat" : seat == kBike ? "stays, a bike" : "stays");
    return seat;
}

struct V2 { float a, b; tail::V p, q; };
// How the body moves, for the tail.
void motion(Track& tr) {
    const Vector3 at = ENTITY::GET_ENTITY_COORDS(tr.ped, FALSE);
    const float facing = ENTITY::GET_ENTITY_HEADING(tr.ped) / 57.29578f;
    const float way = tr.haveFacing ? apart(at, tr.at0) : 0;
    float fast = ENTITY::GET_ENTITY_SPEED(tr.ped);
    Body b{};
    float d = tr.haveFacing ? facing - tr.facing0 : 0;
    while (d > 3.14159265f) d -= 6.2831853f;
    while (d < -3.14159265f) d += 6.2831853f;
    tr.turned += d;
    tr.turnLow = std::fmin(tr.turnLow, tr.turned), tr.turnHigh = std::fmax(tr.turnHigh, tr.turned);
    b.turned = tr.turned, b.facing = facing, b.limp = PED::IS_PED_RAGDOLL(tr.ped) != FALSE;
    b.car = PED::IS_PED_IN_ANY_VEHICLE(tr.ped, FALSE, FALSE, FALSE) != FALSE;
    const Seat seat = b.car ? seatOf(tr.ped) : kOpen;
    b.indoors = seat == kClosed;
    if (b.car)   // somebody sitting may count as standing still: then the vehicle's speed is the one
        if (const Entity v = PED::GET_VEHICLE_PED_IS_USING(tr.ped, FALSE); v.valid()) fast = std::fmax(fast, ENTITY::GET_ENTITY_SPEED(v));
    if (b.car && !b.indoors) tr.openFast = std::fmax(tr.openFast, fast);
    b.hide = (seat == kClosed && g_hideTail.load()) || (seat == kBoat && g_hideBoat.load()) || (seat == kBike && g_hideBike.load());
    b.handsBusy = (PED::IS_PED_RUNNING_MOBILE_PHONE_TASK(tr.ped, FALSE) & 0xFF) || (PED::IS_PED_IN_MELEE_COMBAT(tr.ped) & 0xFF) ||
                  (&tr == g_track && (PLAYER::IS_PLAYER_FREE_AIMING(PLAYER::GET_PLAYER_INDEX()) & 0xFF));
    b.water = !b.car && PED::IS_PED_SWIMMING(tr.ped) != FALSE;
    // the speed is the game's own (even), its direction the way just gone
    if (way > 0.002f && way < kJump && std::isfinite(fast)) b.speed = {(at.x - tr.at0.x) * fast / way, (at.y - tr.at0.y) * fast / way, (at.z - tr.at0.z) * fast / way};
    {
        Hold h;
        const float ease = 0.45f;   // evens out what is left
        b.speed = tr.body.speed + (b.speed - tr.body.speed) * ease;
        // put elsewhere, or turned further in one frame than a body turns by itself (a cut in a scene): the tail starts from rest
        b.fresh = tr.body.fresh || way >= kJump || std::fabs(d) > kCut;
        b.freshHair = tr.body.freshHair || way >= kJump || std::fabs(d) > kCut;
        if (way >= kJump || std::fabs(d) > kCut) b.speed = {0, 0, 0};
        tr.body = b;
    }
    tr.at0 = at, tr.facing0 = facing, tr.haveFacing = true;

    // Hands at the mouth, for the log: where the wrist is once it has been there for half a second.
    {
        V2 seen_;
        { Hold h; seen_ = {tr.reached[0], tr.reached[1], tr.wrist[0], tr.wrist[1]}; }
        const int w = seen_.b > seen_.a ? 1 : 0;
        const float part = w ? seen_.b : seen_.a;
        const tail::V at_ = w ? seen_.q : seen_.p;
        static int told = 0;
        if (part < 0.3f) tr.handSince = 0;
        else if (tr.handSince == 0) tr.handSince = nowMs();
        else if (tr.handSince > 0 && nowMs() - tr.handSince > 500) {
            tr.handSince = -1;
            if (told++ < 60) say("%s hand at the mouth: wrist %.0f cm forward, %.0f to the side, %.0f up from the head's joint; moved on by %.0f %% of the way", w ? "right" : "left", -at_.y * 100, std::fabs(at_.x) * 100, at_.z * 100, part * 100);
        }
    }

    // Swimming, for the log: how the pose holds the hips (0 = upright, 90 = flat). Whether the game tips the pose or the whole body isn't known yet.
    if (b.water != tr.swims) tr.swims = b.water, tr.swimSince = nowMs(), tr.swimTold = 0;
    if (b.water && tr.swimTold < 3 && nowMs() - tr.swimSince > 2000 * (tr.swimTold + 1)) {
        ++tr.swimTold;
        float lean;
        { Hold h; lean = tr.lean; }
        const Vector3 whole_ = ENTITY::GET_ENTITY_ROTATION(tr.ped, 2);
        static int told = 0;
        if (told++ < 30) say("swimming: hips tipped %.0f degrees in the pose, the body itself %.0f / %.0f, %.1f m/s", lean * 57.3f, whole_.x, whole_.y, tail::len(b.speed));
    }

    // In a ragdoll: keep the hips and the tail bones' parents as the game's physics left them, and see whether the tail went with them.
    if (const Plan* p = tr.plan.load(); p && p->tail && b.limp && g_tailOn.load()) {
        const uint8_t* buf = nullptr;
        int posed = 0;
        auto entry = [&](int bone, Entry& e) {
            int16_t k = -1;
            return bone >= 0 && rd(buf + size_t(2 * posed + 1) * 48 + 2 * bone, k) && k >= 0 && k < posed && rd(buf + size_t(posed + 1 + k) * 48, e);
        };
        Last l{};
        Entry tip{}, mine;
        l.good = rd(tr.skel, buf) && rd(tr.skel + 0x1D8, posed) && posed > 0 && posed <= kMaxBones && entry(p->pelvis, l.hips);
        for (int i = 0; i < tail::N; ++i) l.good = l.good && entry(p->up[i], l.up[i]);
        const bool seen = l.good && entry(p->joint[tail::N - 1], tip);
        {
            Hold h;
            tr.last = l, mine = tr.tipLocal;
        }
        if (seen && tr.ragdoll) {
            const Entry& u = l.up[tail::N - 1];
            const tail::V want = vOf(u) + tail::rot(qOf(u), tail::V{mine.t[0] * u.s[0], mine.t[1] * u.s[1], mine.t[2] * u.s[2]});
            const float off = tail::len(want - vOf(tip));
            tr.ragMost = std::fmax(tr.ragMost, off), tr.ragSum += off, ++tr.ragTicks;
        }
    }
    if (b.limp != tr.ragdoll) {
        if (!b.limp) {
            { Hold h; tr.last.good = false; }
            say("ragdoll over: %u frames with the tail, its tip %.0f mm from where the game's physics should carry it (most %.0f mm)", tr.ragTicks,
                tr.ragTicks ? tr.ragSum / tr.ragTicks * 1000 : 0.0, tr.ragMost * 1000);
        }
        tr.ragTicks = 0, tr.ragSum = 0, tr.ragMost = 0;
        tr.ragdoll = b.limp;
    }
}

// Does this body's skeleton have the tail? Its last tail bone then lies far from the first one, which carries it; in the game's own bodies it doesn't.
bool hasTail(const uint8_t* part) {
    static uint8_t records[1024 * 0x50];
    const uint8_t* at = nullptr;
    uint16_t count = 0;
    if (!rd(part + 0x6C, count) || !rd(part + 0x28, at) || count < 50 || count > 1024 || !copyFrom(records, at, size_t(count) * 0x50)) return false;
    for (int i = 0; i < count; ++i) {
        uint16_t t;
        memcpy(&t, records + size_t(i) * 0x50 + 0x4A, 2);
        if (t != kTailTag[tail::N - 1]) continue;
        tail::V v;
        memcpy(&v, records + size_t(i) * 0x50 + 0x10, 12);
        return tail::len(v) > 0.7f;
    }
    return false;
}

// Every other Jason and Lucia: watched every frame, let go the moment they are gone.
double g_listMs = 0, g_listMost = 0;
uint32_t g_lists = 0;
void others(const Ped& me, const uint8_t* mine) {
    static double next = 0, forget = 0;
    static Entity all[1024];
    static int n = 0, at = 0;
    static bool found = false;
    static const uint8_t* wanted = nullptr;
    static int leaveAt = 0;
    for (auto& a : g_ask) {
        const uint8_t* part = a.load();
        if (!part) continue;
        const int home = placeOf(part);
        int free_ = home;
        for (int i = 3; i >= 0; --i) if (!g_known[(home + i) & 255].part.load()) free_ = (home + i) & 255;
        g_known[free_].part.store(nullptr);
        g_known[free_].tail.store(hasTail(part));
        g_known[free_].part.store(part, std::memory_order_release);
        a.store(nullptr);
    }
    if (nowMs() >= forget) {   // the game may put another body's skeleton at the same place
        for (Known& k : g_known) k.part.store(nullptr);
        forget = nowMs() + 10000;
    }
    // A body that is in no list is asked for again after 5 seconds, then 10, 20 and so on up to two minutes.
    struct Left { const uint8_t* skel; double until, wait; };
    static Left left[16];
    for (int i = 0; i < 16; ++i) if (left[i].skel && nowMs() >= left[i].until) g_leave[i].store(nullptr);
    if (at >= n && nowMs() >= next && (wanted = g_stranger.exchange(nullptr)) != nullptr) {
        const double t0 = nowMs();
        n = std::min(worldGetAll(VH_WORLD_PEDS, all, 1024), 1024), at = 0, found = false;
        const double took = nowMs() - t0;
        g_listMs += took, g_listMost = std::fmax(g_listMost, took), ++g_lists;
        next = nowMs() + 300;
    }
    if (at < n) {
        for (const int to = std::min(n, at + 24); at < to; ++at) {
            if (all[at] == me || !ENTITY::DOES_ENTITY_EXIST(all[at])) continue;
            const uint32_t model = ENTITY::GET_ENTITY_MODEL(all[at]);
            if (model != kJason && model != kLucia) continue;
            Track* room = nullptr;
            bool have = false;
            for (int j = 1; j < kTracks; ++j) {
                have |= g_track[j].used && g_track[j].ped == all[at];
                if (!g_track[j].used && !room) room = &g_track[j];
            }
            if (!have && room) take(*room, all[at], model), found = true;
        }
        if (at >= n) {
            if (!found) {
                int slot = -1;
                for (int i = 0; i < 16; ++i) if (left[i].skel == wanted) slot = i;
                if (slot < 0) left[slot = leaveAt++ & 15] = {wanted, 0, 2500};
                left[slot].wait = std::fmin(120000.0, left[slot].wait * 2), left[slot].until = nowMs() + left[slot].wait;
                g_leave[slot].store(wanted);
            }
            g_stranger.store(nullptr);
        }
    }
    bool mayRead = true;
    for (int j = 1; j < kTracks; ++j) {
        Track& tr = g_track[j];
        if (!tr.used) continue;
        if (tr.ped == me || !ENTITY::DOES_ENTITY_EXIST(tr.ped) || ENTITY::GET_ENTITY_MODEL(tr.ped) != tr.model) {
            drop(tr);
            continue;
        }
        const uint8_t* now = skeletonOf(tr.ped);
        if (now == mine) now = nullptr;   // the played body under a second handle: it has its tail already
        const uint8_t* was = tr.skel;
        char who[40];
        snprintf(who, sizeof who, "%s in the scene", whoIs(tr.model));
        const bool good = follow(tr, now, mayRead, who);
        if (now && was != now) mayRead = false;
        if (good && tr.wasTail) motion(tr);
    }
}

// The tail starts from rest when it is switched on again; the values in use are written down once they stand still for two seconds.
void watchSettings() {
    static int seen[2 * kSettings + 10], saidLast[2 * kSettings + 10], on = 1;
    static bool started = false;
    static double since = 0;
    static int told = 0;
    int now[2 * kSettings + 10];
    for (int i = 0; i < 2 * kSettings; ++i) now[i] = g_set[i / kSettings][i % kSettings].load();
    now[2 * kSettings] = g_tailOn.load(), now[2 * kSettings + 1] = g_hideHead.load(), now[2 * kSettings + 2] = g_hideTail.load(), now[2 * kSettings + 3] = g_foldEars.load(), now[2 * kSettings + 4] = g_phoneView.load();
    now[2 * kSettings + 5] = g_reachOn.load(), now[2 * kSettings + 6] = g_reachOut.load(), now[2 * kSettings + 7] = g_reachUp.load(), now[2 * kSettings + 8] = g_hideBoat.load(), now[2 * kSettings + 9] = g_hideBike.load();
    if (!on && now[2 * kSettings])
        for (Track& tr : g_track) tr.newTail.store(true);
    on = now[2 * kSettings];
    if (!started) {
        started = true;
        for (int i = 0; i < 2 * kSettings; ++i) saidLast[i] = normalOf(i / kSettings, i % kSettings);
        saidLast[2 * kSettings] = saidLast[2 * kSettings + 1] = saidLast[2 * kSettings + 2] = saidLast[2 * kSettings + 3] = saidLast[2 * kSettings + 4] = saidLast[2 * kSettings + 5] = 1;
        saidLast[2 * kSettings + 6] = kReachOut, saidLast[2 * kSettings + 7] = kReachUp;
        memcpy(seen, saidLast, sizeof seen);
    }
    if (memcmp(now, seen, sizeof now)) return memcpy(seen, now, sizeof seen), since = nowMs(), void();
    if (!memcmp(now, saidLast, sizeof now) || nowMs() - since < 2000 || told >= 200) return;
    memcpy(saidLast, now, sizeof saidLast), ++told;
    for (int w = 0; w < 2; ++w) {
        const int* v = now + w * kSettings;
        say("settings, %s: stiffness %d, side swing %d, settle speed %d, idle sway %d, walking sway %d, maximum bend %d, swimming %d, turn looseness %d, ears %d %d %d %d %d %d %d, hair %d %d %d %d %d %d %d", w ? "Lucia" : "Jason", v[0], v[1], v[2], v[3], v[4], v[5], v[6], v[7], v[8], v[9], v[10], v[11], v[12], v[13], v[14], v[15], v[16], v[17], v[18], v[19], v[20], v[21]);
    }
    say("settings: tail movement %s, head in first person %s, tail in closed vehicles %s, on boats %s, on bikes %s, ears under a roof %s", on ? "on" : "OFF", now[2 * kSettings + 1] ? "hidden" : "SHOWN", now[2 * kSettings + 2] ? "hidden" : "SHOWN", now[2 * kSettings + 8] ? "HIDDEN" : "shown", now[2 * kSettings + 9] ? "HIDDEN" : "shown", now[2 * kSettings + 3] ? "folded" : "UP");
}

bool g_phoneUp = false;
// The wrist of a hand that holds a phone to the ear: beside the head, not in front of the face (metres: sideways, backwards, up).
// In the game's calls the wrist is 16 to 19 cm from the head's joint. In a quick turn the hand that reads swings to the side too, but stays
// 27 to 30 cm away: that is nearCall alone, and counts only when it lasts.
bool nearCall(tail::V w) { const float side = std::fabs(w.x); return side > 0.04f && side < 0.26f && w.y > -0.17f && w.y < 0.14f && w.z > -0.24f && w.z < 0.14f; }
bool atEar(tail::V w) { return nearCall(w) && tail::len(w) < 0.215f; }
// ... and of one that holds it up to be read. Seen in the game: 21 to 33 cm in front and at most 16 below the head's joint, 41 and 24 on its
// way. A held gadget (key cloner, car scanner) runs the same task, but its hand is further out and 32 to 47 cm below: not reading.
bool inFront(tail::V w) { return std::fabs(w.x) < 0.35f && w.y < -0.19f && w.z > -0.27f && tail::len(w) < 0.62f; }
// The phone's camera app (scanning a car or a place) holds the phone in the left hand and out in front, with the right one low. Texts and
// apps are read in the right hand: in the game's logs that told all of them apart. A scan keeps the view it had.
bool scans(tail::V left, tail::V right) { return std::fabs(left.x) < 0.55f && left.y < -0.19f && left.z > -0.35f && tail::len(left) < 1.f && right.z < -0.27f; }

// Back to third person after a first person that we asked for. ViceHook's -1 only takes the request away, and the game itself never goes back
// without one: when a scene (a car being delivered) ends just then, the game brings back the first person it remembered and stays in it.
// So third person is asked for until it has held for a moment with the camera at the character, and once more if the game undoes it.
// While the phone is still up (a call, a scan, the photo camera) it is asked for all the time, as the game would go back to that first person
// the moment nobody asks: a call stayed in first person that way.
struct ViewBack { int step = 0, tries = 0; double from = 0, third = 0, held = 0, last = 0; } g_back;
void thirdPerson(double t) { cameraViewModeSet(0), g_back = {1, 0, t, 0, 0, t}; }
void viewBack(Ped me, int mode, double t, bool up) {
    if (!g_back.step) return;
    const double dt = std::fmin(100., t - g_back.last);
    g_back.last = t;
    if (g_back.step == 1) {
        const bool here = me.valid() && apart(CAM::GET_FINAL_RENDERED_CAM_COORD(), PED::GET_PED_BONE_COORDS(me, kHeadTag, Vector3{})) < 12;
        g_back.third = mode == 0 && here ? g_back.third + dt : 0;
        // still in first person a second later: something else keeps it there (a first-person key), leave it to them
        g_back.held = mode == 2 && here ? g_back.held + dt : 0;
        if (g_back.held > 1000) return cameraViewModeSet(-1), g_back.step = 0, void();
        if (up) g_back.from = t;
        if (up || (g_back.third < 400 && t - g_back.from < 15000)) return;
        cameraViewModeSet(-1), g_back.step = 2, g_back.from = t;
    } else if (mode == 2 && g_back.tries < 5) {
        say("phone: the game went back to first person by itself, third person asked for again");
        cameraViewModeSet(0), g_back.step = 1, ++g_back.tries, g_back.from = t, g_back.third = g_back.held = 0;
    } else if (t - g_back.from > 1500) {
        g_back.step = 0;
    }
}

// The phone is held up to be read: first person while it is, and the view from before afterwards. In a call, with the phone at the ear,
// the view stays or goes back. The game has one answer for both, so the hand tells. True: the view didn't change, so hide the head as it is.
// Already in first person, in a vehicle or in a ragdoll nothing is asked for.
bool phoneView(const Ped& me, bool good, int mode) {
    constexpr double kEar = 100, kSteady = 120, kSteadyAfterCall = 400, kHeld = 600, kHeldAfterCall = 1500, kScan = 200, kScanRead = 500, kNear = 2000;   // milliseconds
    static bool was = false, asked = false, reading = false, call = false, scan = false, afar = false, inView = false, saidView = false, saidNone = false;
    static double since = 0, from = 0, seen = -1e9, ear = 0, still = 0, held = 0, aim = 0, side = 0, last = 0;
    static tail::V before[2]{};
    static uint32_t count = 0;
    static int told = 0, looks = 0;
    const double t = nowMs();
    const bool may = good && g_phoneView.load() && !(PED::IS_PED_IN_ANY_VEHICLE(me, FALSE, FALSE, FALSE) & 0xFF) && !(PED::IS_PED_RAGDOLL(me) & 0xFF);
    if (may && (PED::IS_PED_RUNNING_MOBILE_PHONE_TASK(me, FALSE) & 0xFF)) seen = t;
    const bool up = may && t - seen < 250;
    g_phoneOut.store(up);
    static int on = 1;   // the switch in the menu: off also brings back a view that got stuck in first person
    if (const int now = g_phoneView.load(); now != on) {
        if (on = now; !now && mode == 2) thirdPerson(t), asked = false;
    }
    viewBack(me, mode, t, up);
    tail::V hand[2];
    uint32_t measured;
    { Hold h; hand[0] = g_track[0].phoneHand[0], hand[1] = g_track[0].phoneHand[1], measured = g_track[0].phoneSeen; }
    auto where = [&](const char* what) {   // for the log; whether the conversation answer means a call isn't known yet, so it only stands there
        if (told++ < 300) say("phone: %s after %.1f s; left wrist %.0f cm forward, %.0f to the side, %.0f up, right %.0f, %.0f, %.0f; in a conversation: %d; holds %08X", what, (t - since) / 1000, -hand[0].y * 100, std::fabs(hand[0].x) * 100,
                             hand[0].z * 100, -hand[1].y * 100, std::fabs(hand[1].x) * 100, hand[1].z * 100, AUDIO::_IS_PED_IN_ANY_CONVERSATION(me, FALSE) & 0xFF, unsigned(WEAPON::_GET_PED_CURRENT_HELD_WEAPON(me)));
    };
    if (up && !was) since = from = last = t, ear = still = held = aim = side = 0, count = measured, looks = 0, asked = reading = call = scan = afar = inView = saidView = saidNone = false;
    if (!up && was) {
        if (asked) thirdPerson(t);
        if (told < 300) say("phone away after %.1f s: %s", (t - since) / 1000, asked ? "the view goes back" : "view left as it is");
        asked = reading = false;
    }
    was = g_phoneUp = up;
    if (!up) return false;
    const double dt = std::fmin(100., t - last);
    last = t;
    if (measured != count) {   // a new pose since the last frame
        const bool there = atEar(hand[0]) || atEar(hand[1]);
        const float most = 0.25f * float(dt) / 1000 + 0.002f;   // a hand still on its way is quicker than this
        const bool calm = tail::len(hand[1] - before[1]) < most, read = !there && inFront(hand[1]);
        side = nearCall(hand[0]) || nearCall(hand[1]) ? side + dt : 0;
        ear = there ? ear + dt : 0;
        still = read && calm ? still + dt : 0;
        held = read ? held + dt : 0;   // on a walk the hand is never quite calm
        aim = !there && scans(hand[0], hand[1]) ? aim + dt : 0;
        before[0] = hand[0], before[1] = hand[1], count = measured;
    }
    if (looks < 3 && t - since > (looks == 0 ? 1000 : looks == 1 ? 4000 : 10000)) ++looks, where(call ? "a call" : scan ? "a scan" : reading ? "read" : "not told yet");
    if (ear >= kEar || side >= kNear) {
        if (!call) {
            where(asked ? "at the ear, the view goes back" : "at the ear, the view stays");
            if (asked) thirdPerson(t);
            asked = reading = scan = false, call = true;
        }
        from = t;
        return false;
    }
    if (aim >= (reading ? kScanRead : kScan)) {
        if (!scan) {
            where(asked ? "in the left hand (a scan), the view goes back" : "in the left hand (a scan), the view stays");
            if (asked) thirdPerson(t);
            asked = reading = call = false, scan = true;
        }
        from = t;
        return false;
    }
    if (!reading) {
        const bool late = call || scan;
        if (still < (late ? kSteadyAfterCall : kSteady) && held < (late ? kHeldAfterCall : kHeld)) return false;
        // The game brings its camera to the head when the phone is read, and only then. The hand alone can't tell a scan from it.
        if (mode != 2) {
            const float cam = apart(CAM::GET_FINAL_RENDERED_CAM_COORD(), PED::GET_PED_BONE_COORDS(me, kHeadTag, Vector3{}));
            if (!(cam < kCamRead)) {
                if (!afar && told < 300) where("held like reading, but the camera stays away: the view stays"), say("phone: the camera is %.2f m from the head", cam);
                afar = true;
                return false;
            }
        }
        asked = (mode == 0 || g_back.step == 1) && cameraViewModeSet(2);
        if (asked) g_back.step = 0;
        reading = true, call = scan = inView = saidView = saidNone = false, from = t;
        where(asked ? "read, first person asked for" : mode == 2 ? "read, already in first person" : "read, first person can't be asked for");
    }
    if (mode == 2 && !saidView && told < 300) say("phone: first person after %.0f ms", t - since), saidView = true;
    // Once it was first person and is no longer, the game itself has gone back (the phone is on its way down): the head is needed at once.
    inView |= mode == 2;
    if (inView || t - from < 1000) return false;
    if (!saidNone && told < 300) say("phone: the view stayed %d, the head is hidden only if the camera is in it", mode), saidNone = true;
    return true;
}

void scriptMain() {
    if (!checkGame()) for (;;) WAIT(1000);
    LARGE_INTEGER hz;
    QueryPerformanceFrequency(&hz);
    g_qpcMs = 1000.0 / double(hz.QuadPart);
    readCharacters();
    double t0 = nowMs();
    for (int tries = 0; !putHook(); ++tries) {
        if (tries == 10) {
            say("off: the hook could not be put in");
            for (;;) WAIT(1000);
        }
        WAIT(1000);
        t0 = nowMs();
    }
    say("0.15.0-rc3 ready: tiny head in first person, moving tail on every Jason and Lucia (hook put in in %.1f ms)", nowMs() - t0);

    Track& mine = g_track[0];
    int lastMode = -9, reports = 0, eyeTold = 0, gazeTold = 0;
    bool hidden = false, saidDead = false, saidFar = false, haveLast = false;
    int farFrames = 0;
    Vector3 lastHead{};
    float mostRaw = 0, mostStep = 0;   // while hidden: the camera's plain distance, the head's step a frame
    uint32_t passes0 = 0, swung0 = 0, ticks = 0, lost = 0;
    double nextReport = nowMs() + 30000;
    double frame0 = nowMs(), workMs = 0, workMost = 0;   // the script's own time in a frame, natives included
    uint32_t frames = 0;
    enum { kFind, kOthers, kPhone, kMotion, kParts };   // where that time goes
    double partMs[kParts]{}, partAt = 0;
    auto done = [&](int part) { if (!g_log.load(std::memory_order_relaxed)) return; const double t = nowMs(); partMs[part] += t - partAt, partAt = t; };
    auto rest = [&] {
        const double took = nowMs() - frame0;
        workMs += took, workMost = std::fmax(workMost, took), ++frames;
        WAIT(0);
        frame0 = nowMs();
    };
    for (;; rest()) {
        if (g_dead.load()) {
            if (!saidDead) say("off: a fault in the pose work, nothing is changed any more"), saidDead = true;
            continue;
        }
        partAt = nowMs();
        watchSettings();
        const Ped me = PLAYER::PLAYER_PED_ID();
        const uint8_t* now = me.valid() ? skeletonOf(me) : nullptr;
        if (now && (!mine.used || mine.ped != me)) {
            const bool again = mine.used;
            take(mine, me, ENTITY::GET_ENTITY_MODEL(me));
            if (again) passes0 = swung0 = 0;
        }
        const bool good = follow(mine, now, true, "character");
        g_headOf.store(good ? now : nullptr);
        done(kFind);
        others(me, now);
        done(kOthers);
        const int mode = cameraViewMode();
        const bool byPhone = phoneView(me, good, mode);
        done(kPhone);
        if (!good) continue;
        const uint8_t* skel = mine.skel;
        motion(mine);
        done(kMotion);

        // First person, and the picture really is from the head (not a cutscene, a car's outside view or a free camera).
        if (mode != lastMode) say("camera view mode %d", mode), lastMode = mode, saidFar = false;
        const bool wanted = g_hideHead.load() != 0;
        bool first = mode == 2 && wanted;
        float raw = 0, path = 0, step = 0;
        if (first) {
            const Vector3 c = CAM::GET_FINAL_RENDERED_CAM_COORD(), h = PED::GET_PED_BONE_COORDS(me, kHeadTag, Vector3{});
            raw = apart(c, h), step = haveLast ? apart(h, lastHead) : 0;
            path = haveLast ? fromPath(c, h, lastHead) : raw;
            lastHead = h, haveLast = true;
            farFrames = path < (g_phoneUp ? kCamPhone : kCamNear) ? 0 : farFrames + 1;
            first = hidden ? farFrames < kFarFrames : farFrames == 0;
            if (first) mostRaw = std::fmax(mostRaw, raw), mostStep = std::fmax(mostStep, step);
            else if (!hidden && !saidFar) say("first person, but the camera is %.2f m from the head: head left as it is", path), saidFar = true;
        } else {
            haveLast = false, farFrames = 0;
        }
        // The view kept its number though the phone is read: the head goes only if the picture is from it (a free camera may be flying).
        if (byPhone && wanted && !first) first = apart(CAM::GET_FINAL_RENDERED_CAM_COORD(), PED::GET_PED_BONE_COORDS(me, kHeadTag, Vector3{})) < kCamNear;
        if (first != hidden) {
            hidden = first;
            g_size.store(first ? kTiny : 1.f);
            ticks = lost = 0;
            if (first) say("first person: head hidden (camera %.2f m, from the path %.2f m, step %.2f m)", raw, path, step), mostRaw = mostStep = 0;
            else say("head back: %s (camera %.2f m, from the path %.2f m; while hidden up to %.2f m, step up to %.2f m)",
                     !wanted ? "switched off in the menu" : mode == 2 ? "the camera left the head" : "not first person", raw, path, mostRaw, mostStep);
        } else if (hidden) {
            // Is the head still small when the frame's scripts run? Otherwise something in the game poses it again after us.
            const uint8_t* buf = nullptr;
            int posed = 0;
            int16_t k = -1;
            float s = 0;
            const Plan* p = mine.plan.load();
            if (p && rd(skel, buf) && rd(skel + 0x1D8, posed) && rd(buf + size_t(2 * posed + 1) * 48 + 2 * p->head, k) && k >= 0 &&
                rd(buf + size_t(posed + 1 + k) * 48 + 32, s)) {
                ++ticks;
                if (s > 0.1f) ++lost;
                if (ticks == 120) say("head check: small in %u of 120 frames, %u passes changed so far", 120 - lost, g_applied.load());
            }
        }

        // Where the game wants it to look, for the log: a line every two seconds while one of its bones says something, and when that ends.
        if (mine.plan.load() && mine.plan.load()->eyes.there && gazeTold < 240 && g_log.load(std::memory_order_relaxed)) {
            static double next = 0;
            static bool spoke = false, told = false;
            static uint32_t frames_ = 0, said[3]{};
            Track::Gaze g;
            { Hold h; g = mine.gaze; }
            const bool any = g.says[0] || g.says[1] || g.says[2];
            ++frames_;
            for (int i = 0; i < 3; ++i) said[i] += g.says[i];
            if (!told && mine.eyePasses > 30) told = true, say("gaze: the game's look bones on this body: focus %s, eye line %s, target %s", g.there[0] ? "yes" : "no", g.there[1] ? "yes" : "no", g.there[2] ? "yes" : "no");
            if ((any && nowMs() >= next) || (spoke && !any)) {
                ++gazeTold, next = nowMs() + 2000;
                auto word = [](char (&b)[40], bool on, float x, float y) { if (on) snprintf(b, sizeof b, "%.0f / %.0f", x, y); else snprintf(b, sizeof b, "-"); };
                char a[3][40];
                for (int i = 0; i < 3; ++i) word(a[i], g.says[i], g.x[i], g.y[i]);
                say("gaze (left / up, degrees against the body): head %.0f / %.0f, focus %s, eye line %s, target %s at %.1f m; %s %.0f / %.0f against the head", g.headX, g.headY, a[0], a[1], a[2], g.says[2] ? g.far_ : 0.f, g.follows ? "eyes" : "not followed,", g.eyeX, g.eyeY);
            }
            spoke = any;
            if (frames_ == 1500) say("gaze: of 1500 frames the focus spoke in %u, the eye line in %u, the target in %u", said[0], said[1], said[2]), frames_ = said[0] = said[1] = said[2] = 0;
        }
        // Are the eyes still where we put them when the frame's scripts run? Told once a plan, a few times.
        if (const Plan* p = mine.plan.load(); p && p->eyes.there && eyeTold < 6 && g_log.load(std::memory_order_relaxed)) {
            static const Plan* of = nullptr;
            static uint32_t seen = 0, off = 0, passes = 0;
            if (of != p) of = p, seen = off = 0;
            const uint8_t* buf = nullptr;
            int posed = 0;
            Entry mineNow[eyes::kBones], there[eyes::kBones];
            uint32_t now_;
            { Hold h; memcpy(mineNow, mine.eyeLocal, sizeof mineNow), now_ = mine.eyePasses; }
            bool can = now_ != passes && rd(skel, buf) && rd(skel + 0x1D8, posed) && posed > 0 && posed <= kMaxBones;
            passes = now_;
            for (int i = 0; can && i < eyes::kBones; ++i) {
                int16_t k = -1;
                if (p->eyes.joint[i] < 0) { there[i] = mineNow[i]; continue; }
                can = rd(buf + size_t(2 * posed + 1) * 48 + 2 * p->eyes.joint[i], k) && k >= 0 && k < posed && rd(buf + size_t(k) * 48, there[i]);
            }
            if (can) {
                bool same = true;
                for (int i = 0; i < eyes::kBones; ++i) {
                    same &= tail::len(vOf(there[i]) - vOf(mineNow[i])) < 0.0005f;
                    for (int a = 0; a < 4; ++a) same &= std::fabs(there[i].q[a] - mineNow[i].q[a]) < 0.001f;
                }
                ++seen, off += !same;
                if (seen == 300) say("eye check: where we put them in %u of 300 frames, blinked %d times so far", 300 - off, mine.eye.blinked), ++eyeTold;
            }
        }

        if (!g_log.load(std::memory_order_relaxed)) {   // switched on again, the next report starts afresh
            workMs = workMost = 0, frames = 0, passes0 = mine.passes.load(), swung0 = mine.swung.load(), nextReport = frame0 + 60000;
            for (double& p : partMs) p = 0;
        } else if (reports < 60 && nowMs() >= nextReport) {
            const uint32_t all = mine.passes.load(), sw = mine.swung.load();
            double cost, most;
            float far_;
            {
                Hold h;
                cost = mine.costMs, most = mine.costMost, far_ = mine.swing;
                mine.costMs = mine.costMost = 0, mine.swing = 0;
            }
            double hairMs, hairMost;
            float hairBent;
            uint32_t hairs_;
            {
                Hold h;
                hairMs = mine.hairMs, hairMost = mine.hairMost, hairBent = mine.hairBent, hairs_ = mine.hairPasses;
                mine.hairMs = mine.hairMost = 0, mine.hairBent = 0, mine.hairPasses = 0;
            }
            if (hairs_) say("ears and hair: %u passes, bent up to %.0f degrees, %.3f ms a pass (most %.3f)", hairs_, hairBent * 57.3f, hairMs / hairs_, hairMost);
            if (sw != swung0) say("tail: %u of %u passes, tip up to %.2f m from rest, %.3f ms a pass (most %.3f)", sw - swung0, all - passes0, far_, cost / (sw - swung0), most);
            if (frames) say("script: %.3f ms a frame over %u frames (most %.2f); list of people fetched %u times, %.2f ms each (most %.2f)", workMs / frames, frames, workMost, g_lists,
                            g_lists ? g_listMs / g_lists : 0.0, g_listMost);
            double eyeMs, eyeMost;
            uint32_t eyes_;
            {
                Hold h;
                eyeMs = mine.eyeMs, eyeMost = mine.eyeMost, eyes_ = mine.eyeCount;
                mine.eyeMs = mine.eyeMost = 0, mine.eyeCount = 0;
            }
            if (eyes_) say("eyes: %u passes, %.4f ms a pass (most %.3f)", eyes_, eyeMs / eyes_, eyeMost);
            if (mine.openFast > 1) say("in an open vehicle: up to %.0f m/s", mine.openFast), mine.openFast = 0;
            if (frames) say("script, ms a frame: finding the body %.3f, others in the scene %.3f, view and phone %.3f, how the body moves %.3f", partMs[kFind] / frames, partMs[kOthers] / frames, partMs[kPhone] / frames, partMs[kMotion] / frames);
            for (double& p : partMs) p = 0;
            workMs = workMost = g_listMs = g_listMost = 0, frames = g_lists = 0;
            passes0 = all, swung0 = sw, nextReport = nowMs() + 60000, ++reports;
        }
    }
}

// ---- the page in Kerosene's menu -------------------------------------------------------------------
// Kerosene finds the two exported functions below by itself. All of this runs on its menu fiber; a row only stores a number.
const KeroseneApiV1* g_kero = nullptr;
KeroItem g_row[2][kSettings];

void KEROSENE_CALL onNumber(void* user, int32_t v) {
    const auto i = static_cast<int>(reinterpret_cast<intptr_t>(user));
    if (i >= 0 && i < 2 * kSettings) g_set[i / kSettings][i % kSettings].store(v);
}
void KEROSENE_CALL onSwitch(void* user, int32_t v) { static_cast<std::atomic<int>*>(user)->store(v != 0); }
void KEROSENE_CALL onReset(void* user) {
    const auto at = static_cast<int>(reinterpret_cast<intptr_t>(user)), w = at & 1;   // the page: 0 and 1 the tails, 2 and 3 ears and hair
    if (at < 0 || at > 3) return;
    for (int i = at < 2 ? 0 : int(kEars); i < (at < 2 ? int(kEars) : int(kSettings)); ++i) {
        g_set[w][i].store(normalOf(w, i));
        if (g_kero && g_row[w][i]) g_kero->item_set_int(g_kero->context, g_row[w][i], normalOf(w, i));
    }
    char line[60];
    snprintf(line, sizeof line, "%s: back to normal", kPage[at]);
    if (g_kero) g_kero->notify(g_kero->context, line);
}
KeroItem g_eyeRow[2][kEyeSettings], g_holdRow[2];
void KEROSENE_CALL onResetEyes(void* user) {
    const auto w = static_cast<int>(reinterpret_cast<intptr_t>(user)) & 1;
    for (int i = 0; i < kEyeSettings; ++i) {
        g_eye[w][i].store(kEyeSetting[i].normal);
        if (g_kero && g_eyeRow[w][i]) g_kero->item_set_int(g_kero->context, g_eyeRow[w][i], kEyeSetting[i].normal);
    }
    g_eyeHold[w].store(0);
    if (g_kero && g_holdRow[w]) g_kero->item_set_int(g_kero->context, g_holdRow[w], 0);
    char line[60];
    snprintf(line, sizeof line, "%s: back to normal", kEyePage[w]);
    if (g_kero) g_kero->notify(g_kero->context, line);
}
void KEROSENE_CALL onPlain(void* user, int32_t v) { static_cast<std::atomic<int>*>(user)->store(v); }
KeroItem g_handRow[2];
void KEROSENE_CALL onResetHands(void*) {
    g_reachOut.store(kReachOut), g_reachUp.store(kReachUp);
    if (!g_kero) return;
    if (g_handRow[0]) g_kero->item_set_int(g_kero->context, g_handRow[0], kReachOut);
    if (g_handRow[1]) g_kero->item_set_int(g_kero->context, g_handRow[1], kReachUp);
    g_kero->notify(g_kero->context, "Eating and Drinking: back to normal");
}
void allNormal() {
    for (int w = 0; w < 2; ++w) for (int i = 0; i < kSettings; ++i) g_set[w][i].store(normalOf(w, i));
    g_tailOn.store(1), g_hideHead.store(1), g_hideTail.store(1), g_foldEars.store(1), g_phoneView.store(1), g_hideBoat.store(0), g_hideBike.store(0);
    g_reachOn.store(1), g_reachOut.store(kReachOut), g_reachUp.store(kReachUp);
    for (auto& who : g_eye) for (int i = 0; i < kEyeSettings; ++i) who[i].store(kEyeSetting[i].normal);
    g_log.store(1), g_eyeFollow.store(0), g_eyeShut.store(1), g_eyeHold[0].store(0), g_eyeHold[1].store(0);
}

}  // namespace

KEROSENE_ADDON_MANIFEST("local.vicephysics", "VicePhysics", "0.15.0-rc3", 1);
extern "C" KEROSENE_EXPORT int32_t KEROSENE_CALL kerosene_addon_info(KeroseneAddonInfoV1* out) {
    if (!out) return KEROSENE_BAD_ARG;
    out->abi_major = KEROSENE_ADDON_ABI_MAJOR, out->abi_minor = 1, out->flags = 0;
    snprintf(out->id, sizeof out->id, "local.vicephysics");
    snprintf(out->name, sizeof out->name, "VicePhysics");
    snprintf(out->version, sizeof out->version, "0.15.0-rc3");
    return KEROSENE_OK;
}
extern "C" KEROSENE_EXPORT int32_t KEROSENE_CALL kerosene_addon_init(const KeroseneApiV1* api) {
    if (!api || api->abi_major != KEROSENE_ADDON_ABI_MAJOR || !KEROSENE_API_HAS(api, item_set_saved)) return KEROSENE_UNSUPPORTED_ABI;
    void* const c = api->context;
    allNormal();   // the rows start there too; saved values come in on the next frame
    const KeroMenu top = api->menu_create(c, "VicePhysics");
    if (!top) return KEROSENE_ERROR;
    auto keep = [&](KeroItem row) { if (row) api->item_set_saved(c, row, 1); return row; };
    keep(api->add_toggle(c, top, "Tail Movement", "Off: the tails stay stiff. Default: on.", 1, onSwitch, &g_tailOn));
    keep(api->add_toggle(c, top, "Hide Head in First Person", "Off: your own head can block the view. Default: on.", 1, onSwitch, &g_hideHead));
    keep(api->add_toggle(c, top, "Hide Tail in Vehicles", "In cars, planes and helicopters. Default: on.", 1, onSwitch, &g_hideTail));
    keep(api->add_toggle(c, top, "Hide Tail on Boats", "On boats and jet skis. Default: off.", 0, onSwitch, &g_hideBoat));
    keep(api->add_toggle(c, top, "Hide Tail on Bikes", "On motorbikes, bicycles and quads. Default: off.", 0, onSwitch, &g_hideBike));
    keep(api->add_toggle(c, top, "First Person with the Phone", "On foot: while you look at the phone. In a call the view stays as it is. Stuck in first person? Switch this off, then on. Default: on.", 1, onSwitch, &g_phoneView));
    if (hairOn()) keep(api->add_toggle(c, top, "Fold Ears in Vehicles", "Under a roof the ears lie back and the hair lies flat. Default: on.", 1, onSwitch, &g_foldEars));
    keep(api->add_toggle(c, top, "Close Eyes When Down", "The eyes close when you are knocked down or lie still. Default: on.", 1, onSwitch, &g_eyeShut));
    keep(api->add_toggle(c, top, "Eyes Follow the Game", "The pupils go to what the game wants the character to look at, for example somebody who talks. Off: they always look about by themselves. Default: off.", 0, onSwitch, &g_eyeFollow));
    keep(api->add_toggle(c, top, "Write the Log", "Off: VicePhysics watches and measures nothing and writes only errors to ViceHook.log. On helps to find problems. Default: on.", 1, onSwitch, &g_log));
    for (auto& rows : g_row) for (KeroItem& r : rows) r = 0;
    for (int at = 0; at < (hairOn() ? 4 : 2); ++at) {   // ears and hair only once the models have them
        const int w = at & 1;
        const KeroMenu page = api->menu_create(c, kPage[at]);
        if (!page) return KEROSENE_ERROR;
        for (int i = at < 2 ? 0 : int(kEars); i < (at < 2 ? int(kEars) : int(kSettings)); ++i) {
            const Setting& s = kSetting[i];
            if (w == 0 && i == kFront) continue;   // Jason has no front hair
            char label[60];
            if (w == 0 && !strncmp(s.label, "Hair", 4)) snprintf(label, sizeof label, "Mane%s", s.label + 4);
            else snprintf(label, sizeof label, "%s", s.label);
            char what[KEROSENE_MAX_DESCRIPTION + 1], normal[20];   // Kerosene keeps its own copy
            snprintf(normal, sizeof normal, s.fmt, normalOf(w, i));
            snprintf(what, sizeof what, "%s Default: %s.", s.what, normal);
            g_row[w][i] = keep(api->add_int(c, page, label, what, normalOf(w, i), s.low, s.high, s.step, s.fmt, onNumber, reinterpret_cast<void*>(intptr_t(w * kSettings + i))));
        }
        api->add_action(c, page, "Reset to Normal", "Puts every value on this page back.", onReset, reinterpret_cast<void*>(intptr_t(at)));
        api->add_link(c, top, kPage[at], "Changes count at once and are kept.", page);
    }
    for (int w = 0; w < 2; ++w) {
        const KeroMenu look = api->menu_create(c, kEyePage[w]);
        if (!look) return KEROSENE_ERROR;
        g_holdRow[w] = api->add_list(c, look, "Try It Out", "Holds the eyes there while you set the values below. Off: they move by themselves again. Default: Off.", kEyeHold, 6, 0, onPlain, &g_eyeHold[w]);
        for (int i = 0; i < kEyeSettings; ++i) {
            const Setting& s = kEyeSetting[i];
            char what[KEROSENE_MAX_DESCRIPTION + 1], normal[20];
            snprintf(normal, sizeof normal, s.fmt, s.normal);
            snprintf(what, sizeof what, "%s Default: %s.", s.what, normal);
            g_eyeRow[w][i] = keep(api->add_int(c, look, s.label, what, s.normal, s.low, s.high, s.step, s.fmt, onPlain, &g_eye[w][i]));
        }
        api->add_action(c, look, "Reset to Normal", "Puts every value on this page back.", onResetEyes, reinterpret_cast<void*>(intptr_t(w)));
        api->add_link(c, top, kEyePage[w], "Changes count at once and are kept.", look);
    }
    const KeroMenu page = api->menu_create(c, "Eating and Drinking");
    if (!page) return KEROSENE_ERROR;
    keep(api->add_toggle(c, page, "Hands Reach the Mouth", "Off: the hand stops where a person's mouth would be. Default: on.", 1, onSwitch, &g_reachOn));
    g_handRow[0] = keep(api->add_int(c, page, "Further Forward", "How far the hand goes on, away from the face. Default: 6 cm.", kReachOut, 0, 12, 1, "%d cm", onPlain, &g_reachOut));
    g_handRow[1] = keep(api->add_int(c, page, "Further Up", "How far it goes up. Default: 3 cm.", kReachUp, 0, 8, 1, "%d cm", onPlain, &g_reachUp));
    api->add_action(c, page, "Reset to Normal", "Puts both distances back.", onResetHands, nullptr);
    api->add_link(c, top, "Eating and Drinking", "Changes count at once and are kept.", page);
    g_kero = api;
    return KEROSENE_OK;
}
// Switched off in Addon Settings: the page goes, the plugin itself runs on with its normal values.
extern "C" KEROSENE_EXPORT void KEROSENE_CALL kerosene_addon_shutdown() { g_kero = nullptr, allNormal(); }

BOOL APIENTRY DllMain(HMODULE module, DWORD reason, LPVOID) {
    if (reason == DLL_PROCESS_ATTACH) {
        g_self = module;
        unloadHandlerRegister(module, onUnload);
        scriptRegister(module, scriptMain);
    }
    if (reason == DLL_PROCESS_DETACH) scriptUnregister(module);
    return TRUE;
}
