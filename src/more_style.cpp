// Kerosene - style options: Walk Style (Player > Movement).
//
// It goes through the game's own code (game build 1.0.2.1 only). The methods come from other GTA VI mods, named on each
// feature; this C++ is Kerosene's own. Every routine was read in the 1.0.2.1 executable before it was used here (what
// each one takes and does is written beside it), its first bytes are compared with the ones that build has before
// every call, every call and every read of game memory is under SEH, and a fault switches that feature off for the
// session. Everything runs on the script fiber (row actions and tick). Nothing here is remembered by Remember Options:
// nothing turns itself on at a game start.
#include "kerosene.h"
#include "more_style.h"

#include <algorithm>
#include <cstring>
#include <string>
#include <vector>

namespace more_style {
namespace {

constexpr int kMaxStyles = 48;     // walk styles listed (GotTwoApples stops at 64)

// ---- engine access (MSVC on Windows: SEH; elsewhere every call says "unavailable") -------------------------------
#if defined(_WIN32) && defined(_MSC_VER)
// The local player's ped (the global heat.cpp reads too) and its ECS handle.
constexpr uintptr_t kLocalPedRva = 0x0AB56E38, kHandleOff = 0x9C;

// Walk style. Method: GotTwoApples (src/hook.rs enumerate_supported_loco_motion_types, apply_set_movement_clipset_style).
//   0x04D9F7C0 (uint32 ECS handle) -> the ped's locomotion component, 0 when the handle isn't one (it checks the
//              handle's type bits first)
//   0x04BE1420 (CPed*, uint32 style): null check, the ped's locomotion component from +0x9C, then 0x031F88B0(loco +
//              0x1FD0, style), which first checks the archetype at loco +0x2128 has that motion type (0x00424830) and
//              only then writes it to the locomotion blackboard (key 0xD06FDE5E)
//   0x04BEE720 (CPed*): the same, with the blackboard key removed (back to the archetype's own style)
//   0x00EE5F40 (archetype*, uint32 style) -> bool: archetype +0x50 indexed by the style's slot in the global
//              motion-type table (0x0800A268 group count, 0x0800A270 groups: 0x90 bytes each, 16 control bytes (top
//              bit set: empty), 16 slots of 8 bytes from +0x10, the style hash in the first 4)
constexpr uintptr_t kGetLocoRva = 0x04D9F7C0, kSetStyleRva = 0x04BE1420, kResetStyleRva = 0x04BEE720,
                    kHasMotionRva = 0x00EE5F40;
constexpr uintptr_t kMotionGroupsRva = 0x0800A268, kMotionTableRva = 0x0800A270;
constexpr uintptr_t kLocoArchOff = 0x2128, kArchDefaultOff = 0x10;
const uint8_t kGetLocoSig[24] = {0x89, 0xC8, 0x25, 0x00, 0x00, 0x3E, 0x00, 0x3D, 0x00, 0x00, 0x06, 0x00,
                                 0x75, 0x3A, 0x81, 0xE1, 0xFF, 0xFF, 0x01, 0x00, 0x0F, 0xAF, 0x0D, 0xF1};
const uint8_t kSetStyleSig[24] = {0x56, 0x57, 0x48, 0x83, 0xEC, 0x28, 0x48, 0x85, 0xC9, 0x74, 0x38, 0x89,
                                  0xD6, 0x48, 0x89, 0xCF, 0x31, 0xC9, 0x31, 0xD2, 0xE8, 0x47, 0x0D, 0x3E};
const uint8_t kResetStyleSig[24] = {0x48, 0x83, 0xEC, 0x28, 0x48, 0x85, 0xC9, 0x74, 0x22, 0x8B, 0x89, 0x9C,
                                    0x00, 0x00, 0x00, 0xE8, 0x8C, 0x10, 0x1B, 0x00, 0x48, 0x85, 0xC0, 0x74};
const uint8_t kHasMotionSig[24] = {0x48, 0x83, 0xEC, 0x28, 0x48, 0x85, 0xC9, 0x74, 0x11, 0x48, 0x8B, 0x49,
                                   0x50, 0xE8, 0xDE, 0xE8, 0x53, 0xFF, 0x48, 0x85, 0xC0, 0x0F, 0x95, 0xC0};
// The retail styles GotTwoApples lists first (config/rvas.json loco_mt_stairs, loco_mt_style_b, _c, _a, _d).
constexpr uint32_t kSeedStyles[] = {0x12D8587Eu, 0x8DA39637u, 0xCCB21C4Eu, 0x0E185621u, 0x8B5FCAE1u};

using GetLocoFn = uint64_t(__fastcall*)(uint32_t);
using SetStyleFn = void(__fastcall*)(uint64_t, uint32_t);
using ResetStyleFn = void(__fastcall*)(uint64_t);
using HasMotionFn = uint8_t(__fastcall*)(uint64_t, uint32_t);

bool pointerLike(uint64_t p) { return p >= 0x10000ull && (p >> 47) == 0; }

// The routine at rva when its first bytes are the ones 1.0.2.1 has there; 0 otherwise. (No C++ objects in the SEH
// functions below: __try can't unwind them.)
uintptr_t gameFn(uintptr_t rva, const uint8_t* sig, size_t n) {
    if (getGameVersion() != KEROSENE_GAME_BUILD) return 0;
    __try {
        const uintptr_t base = reinterpret_cast<uintptr_t>(getGameBase());
        if (!base || memcmp(reinterpret_cast<const void*>(base + rva), sig, n) != 0) return 0;
        return base + rva;
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        return 0;
    }
}

// The local player's ped and its ECS handle (false: none, or unreadable).
bool guardedPlayerPed(uint64_t* ped, uint32_t* id) {
    *ped = 0;
    *id = 0;
    __try {
        const uintptr_t base = reinterpret_cast<uintptr_t>(getGameBase());
        if (!base) return false;
        const uint64_t p = *reinterpret_cast<const uint64_t*>(base + kLocalPedRva);
        if (!pointerLike(p)) return false;
        const uint32_t h = *reinterpret_cast<const uint32_t*>(p + kHandleOff);
        if (!h) return false;
        *ped = p;
        *id = h;
        return true;
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        return false;
    }
}

// The styles the ped's archetype has (not its own default), seeds first, then the global table: how many (at most
// cap), -1 on a fault.
int guardedStyles(uintptr_t getLoco, uintptr_t hasMotion, uint32_t id, uint32_t* out, int cap) {
    int n = 0;
    __try {
        const uintptr_t base = reinterpret_cast<uintptr_t>(getGameBase());
        const uint64_t loco = reinterpret_cast<GetLocoFn>(getLoco)(id);
        if (!pointerLike(loco)) return 0;
        const uint64_t arch = *reinterpret_cast<const uint64_t*>(loco + kLocoArchOff);
        if (!pointerLike(arch)) return 0;
        const uint32_t def = *reinterpret_cast<const uint32_t*>(arch + kArchDefaultOff);
        const auto has = reinterpret_cast<HasMotionFn>(hasMotion);
        for (uint32_t h : kSeedStyles) {
            if (n >= cap) break;
            if (h == def || !has(arch, h)) continue;
            bool dup = false;
            for (int k = 0; k < n && !dup; ++k) dup = out[k] == h;
            if (!dup) out[n++] = h;
        }
        const uint32_t groups = *reinterpret_cast<const uint32_t*>(base + kMotionGroupsRva);
        const uint64_t table = *reinterpret_cast<const uint64_t*>(base + kMotionTableRva);
        if (!groups || !pointerLike(table)) return n;
        for (uint32_t g = 0; g < groups && g < 4096 && n < cap; ++g) {
            const uint64_t at = table + uint64_t(g) * 0x90;
            const uint8_t* ctrl = reinterpret_cast<const uint8_t*>(at);
            for (int s = 0; s < 16 && n < cap; ++s) {
                if (ctrl[s] & 0x80) continue;  // an empty slot
                const uint32_t h = *reinterpret_cast<const uint32_t*>(at + 0x10 + uint64_t(s) * 8);
                if (!h || h == def) continue;
                bool dup = false;
                for (int k = 0; k < n && !dup; ++k) dup = out[k] == h;
                if (!dup && has(arch, h)) out[n++] = h;
            }
        }
        return n;
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        return -1;
    }
}

bool guardedSetStyle(uintptr_t fn, uint64_t ped, uint32_t hash) {
    __try {
        reinterpret_cast<SetStyleFn>(fn)(ped, hash);
        return true;
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        return false;
    }
}
bool guardedResetStyle(uintptr_t fn, uint64_t ped) {
    __try {
        reinterpret_cast<ResetStyleFn>(fn)(ped);
        return true;
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        return false;
    }
}

#else  // the simulator, and builds that aren't MSVC: no game code to call
uintptr_t gameFn(uintptr_t, const uint8_t*, size_t) { return 0; }
bool guardedPlayerPed(uint64_t* ped, uint32_t* id) { *ped = 0; *id = 0; return false; }
int guardedStyles(uintptr_t, uintptr_t, uint32_t, uint32_t*, int) { return 0; }
bool guardedSetStyle(uintptr_t, uint64_t, uint32_t) { return false; }
bool guardedResetStyle(uintptr_t, uint64_t) { return false; }
constexpr uintptr_t kGetLocoRva = 0, kSetStyleRva = 0, kResetStyleRva = 0, kHasMotionRva = 0;
const uint8_t kGetLocoSig[1] = {}, kSetStyleSig[1] = {}, kResetStyleSig[1] = {}, kHasMotionSig[1] = {};
#endif

// =====================================================================================================================
// Walk Style. Method: GotTwoApples (src/hook.rs enumerate_supported_loco_motion_types, apply_set_movement_clipset_style):
// the styles your ped's locomotion archetype has (the retail ones it names first, then the game's motion-type table,
// each checked with the archetype's own "has this style" lookup), put on with the game's set-movement-style routine,
// taken off with its reset. The styles are bare hashes: Style 1..N, in that order.
// =====================================================================================================================
struct WalkFns { uintptr_t getLoco = 0, set = 0, reset = 0, has = 0; };
bool g_walkOff = false;      // a call faulted: off for this session
bool g_walkSaidSig = false;
int g_walk = 0;              // the list: 0 the game's own, k Style k (for the ped you control now)
// The styles Kerosene put on, per ped (its ECS handle). A ped you leave keeps its style (the Model Changer keeps your
// story character, hidden, and gives control back to it later; an NPC taken over and let go): the row follows the ped
// you control, and Turn Everything Off takes a style off a ped you've left once it's yours again (undo).
struct WalkRec { uint32_t ped = 0, hash = 0; int idx = 0; bool undo = false; };
constexpr size_t kMaxWalkRecs = 8;
std::vector<WalkRec> g_walkRecs;
double g_nextWalkCheck = 0;

WalkRec* walkRec(uint32_t ped) {
    for (WalkRec& r : g_walkRecs) if (r.ped == ped) return &r;
    return nullptr;
}
void forgetWalk(uint32_t ped) {
    g_walkRecs.erase(std::remove_if(g_walkRecs.begin(), g_walkRecs.end(), [ped](const WalkRec& r) { return r.ped == ped; }),
                     g_walkRecs.end());
}
int g_styleCount = -1;       // the count shown (-1 not known)
double g_styleCountAt = -10;

bool walkFns(WalkFns* f) {
    if (g_walkOff) return false;
    f->getLoco = gameFn(kGetLocoRva, kGetLocoSig, sizeof kGetLocoSig);
    f->set = gameFn(kSetStyleRva, kSetStyleSig, sizeof kSetStyleSig);
    f->reset = gameFn(kResetStyleRva, kResetStyleSig, sizeof kResetStyleSig);
    f->has = gameFn(kHasMotionRva, kHasMotionSig, sizeof kHasMotionSig);
    if (f->getLoco && f->set && f->reset && f->has) return true;
    if (!g_walkSaidSig) {
        g_walkSaidSig = true;
        util::log("more_style: walk style: the game's locomotion routines aren't where 1.0.2.1 has them: unavailable");
    }
    return false;
}

void walkFault(const char* where) {
    g_walkOff = true;
    g_walk = 0;
    g_walkRecs.clear();
    util::log("more_style: walk style: %s faulted: Walk Style is off for this session", where);
    util::notify("Walk Style faulted and is off until the game restarts");
}

// The ped you control, only when the local player's ped is that very one (its ECS handle is the one the game's own
// handle lookup gives for game::me()): a stale or wrong pointer is never handed to the game.
bool playerPed(uint64_t* ped, uint32_t* id) {
    if (!guardedPlayerPed(ped, id)) return false;
    const Ped me = game::me();
    vmods::Info in;
    if (!me.valid() || !vmods::inspect(Entity(me), &in) || in.vehicle || !in.entity || in.ecs != *id) return false;
    return true;
}

// The styles for the ped you control: how many (into out), -1 when it can't be read.
int styles(const WalkFns& f, uint32_t id, uint32_t* out) {
    const int n = guardedStyles(f.getLoco, f.has, id, out, kMaxStyles);
    if (n < 0) walkFault("the style list");
    return n;
}

void applyWalk() {
    WalkFns f;
    uint64_t ped = 0;
    uint32_t id = 0;
    if (!walkFns(&f)) {
        g_walk = 0;
        return util::notify(g_walkOff ? "Walk Style is off for this session (it faulted)" : "Walk Style needs game build 1.0.2.1");
    }
    if (!playerPed(&ped, &id)) {
        g_walk = 0;
        return util::notify("Walk Style: your character can't be read now");
    }
    if (g_walk <= 0) {
        if (!guardedResetStyle(f.reset, ped)) return walkFault("the reset");
        g_walk = 0;
        forgetWalk(id);
        return util::notify("Walk style: the game's own");
    }
    uint32_t list[kMaxStyles];
    const int n = styles(f, id, list);
    g_styleCount = n < 0 ? -1 : n;
    g_styleCountAt = util::now();
    if (n < 0) return;
    if (n == 0) {
        g_walk = 0;
        return util::notify("Your character's skeleton has no other walk styles");
    }
    if (g_walk > n) g_walk = n;
    const uint32_t hash = list[g_walk - 1];
    if (!guardedSetStyle(f.set, ped, hash)) return walkFault("the set");
    if (WalkRec* r = walkRec(id)) {
        *r = WalkRec{id, hash, g_walk, false};
    } else {
        if (g_walkRecs.size() >= kMaxWalkRecs) g_walkRecs.erase(g_walkRecs.begin());  // the oldest
        g_walkRecs.push_back(WalkRec{id, hash, g_walk, false});
    }
    util::log("more_style: walk style %d of %d: %08X on ped %08X", g_walk, n, hash, id);
    util::notify("Walk style %d of %d", g_walk, n);
}

std::string styleCountText() {
    const double now = util::now();
    if (now - g_styleCountAt >= 2.0) {
        g_styleCountAt = now;
        WalkFns f;
        uint64_t ped = 0;
        uint32_t id = 0;
        uint32_t list[kMaxStyles];
        g_styleCount = walkFns(&f) && playerPed(&ped, &id) ? styles(f, id, list) : -1;
    }
    if (g_walkOff) return i18n::tr("Off");
    if (g_styleCount < 0) return std::string("?");
    return util::fmt("%d", g_styleCount);
}

// Takes Kerosene's style off the ped you control (false: the reset faulted, and Walk Style is now off).
bool undoWalk(const WalkFns& f, uint64_t ped, uint32_t id) {
    if (!guardedResetStyle(f.reset, ped)) {
        walkFault("the reset");
        return false;
    }
    util::log("more_style: walk style taken off ped %08X", id);
    forgetWalk(id);
    return true;
}

void walkTick(double now) {  // the row follows the ped you control (a model change, a load, an NPC taken over)
    if (g_walkRecs.empty() || g_walkOff || now < g_nextWalkCheck) return;
    g_nextWalkCheck = now + 0.5;
    uint64_t ped = 0;
    uint32_t id = 0;
    if (!guardedPlayerPed(&ped, &id)) return;  // no ped to read (a load): nothing changes
    const WalkRec* r = walkRec(id);
    if (!r) {
        g_walk = 0;  // a ped Kerosene gave no style: its own
        return;
    }
    if (!r->undo) {
        g_walk = r->idx;
        return;
    }
    // Turn Everything Off came while you were someone else: the style comes off now that this ped is yours again.
    WalkFns f;
    if (walkFns(&f) && playerPed(&ped, &id) && walkRec(id) && walkRec(id)->undo) undoWalk(f, ped, id);
    g_walk = 0;
}

void walkReset() {
    if (!g_walkRecs.empty() && !g_walkOff) {
        WalkFns f;
        uint64_t ped = 0;
        uint32_t id = 0;
        if (!walkFns(&f)) {
            g_walkRecs.clear();
        } else {
            if (playerPed(&ped, &id) && walkRec(id) && !undoWalk(f, ped, id)) return;  // faulted: all cleared
            for (WalkRec& r : g_walkRecs) r.undo = true;  // the peds you've left: each when it's yours again
        }
    } else {
        g_walkRecs.clear();
    }
    g_walk = 0;
}

}  // namespace

void walkRows(ui::Menu& m) {
    std::vector<std::string> opts = {"Game Default"};
    for (int i = 1; i <= kMaxStyles; ++i) opts.push_back(util::fmt("Style %d", i));
    m.list("Walk Style", &g_walk, opts, "How you walk, jog and run: any movement style your character's skeleton supports, "
           "through the game's own locomotion code (Style 1 to the count below; Game Default puts its own back). Goes when "
           "you become another character. Game build 1.0.2.1 only.", [] { applyWalk(); })
        .noWrap()
        .noSave()  // never put on by itself at a game start (Remember Options)
        .exp();
    m.info("Walk Styles For You", "How many walk styles the character you control has besides its own.",
           [] { return styleCountText(); })
        .exp();
}

void rows(ui::Menu& m) { walkRows(m); }

void tick(double now) {
    walkTick(now);
}

void reset() {
    walkReset();
}

}  // namespace more_style
