// Kerosene - style options: Walk Style (Player > Movement) and the Mod Shop (Vehicle > Vehicle Modifications).
//
// Both go through the game's own code (game build 1.0.2.1 only). The methods come from other GTA VI mods, named on each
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

constexpr uint64_t kRemovePart = 0xBAF45734DD937C4Eull;  // (vehicle, item): the remove-part native trackers.cpp uses
constexpr int kMaxStyles = 48;     // walk styles listed (GotTwoApples stops at 64)
constexpr int kMaxSlots = 96;      // mod slots listed
constexpr int kMaxItems = 512;     // parts listed per slot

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

// Mod shop. Method: GotTwoApples (src/hook.rs scan_vehicle_lsc_mods, copy_and_free_engine_u32_array,
// max_out_vehicle_lsc_mods), fitted with Kerosene's own add routine (vmods::addPart, as Police Siren does).
//   0x03816DB0 (uint32 ECS handle, atArray<u32>* out): the car's mod component through the ECS accessor (0x04E68150),
//              its kit (+0x2E0) in the item database, and every slot the kit's items go in appended to *out
//   0x03817190 (uint32 ECS handle, uint32 slot, atArray<u32>* out): the kit's items for that slot appended to *out
//   both grow *out with the game's heap (0x04D9C140) and free the old buffer with 0x04D9C130 (jmp to the game's free):
//   the array comes in empty and its buffer goes back through 0x04D9C130. atArray<u32>: +0 capacity, +4 count, +8 data.
constexpr uintptr_t kSlotsRva = 0x03816DB0, kItemsRva = 0x03817190, kFreeRva = 0x04D9C130;
const uint8_t kSlotsSig[24] = {0x41, 0x57, 0x41, 0x56, 0x41, 0x55, 0x41, 0x54, 0x56, 0x57, 0x55, 0x53,
                               0x48, 0x83, 0xEC, 0x38, 0x48, 0x89, 0xD6, 0xE8, 0x88, 0x13, 0x65, 0x01};
const uint8_t kItemsSig[24] = {0x41, 0x57, 0x41, 0x56, 0x41, 0x55, 0x41, 0x54, 0x56, 0x57, 0x55, 0x53,
                               0x48, 0x83, 0xEC, 0x48, 0x4C, 0x89, 0xC6, 0x89, 0xD7, 0xE8, 0xA6, 0x0F};
const uint8_t kFreeSig[16] = {0xE9, 0x1B, 0x00, 0x00, 0x00, 0xCC, 0xCC, 0xCC, 0xCC, 0xCC, 0xCC, 0xCC, 0xCC, 0xCC, 0xCC, 0xCC};

struct GameArray { uint32_t cap, count; uint32_t* data; };  // atArray<u32>
using GetLocoFn = uint64_t(__fastcall*)(uint32_t);
using SetStyleFn = void(__fastcall*)(uint64_t, uint32_t);
using ResetStyleFn = void(__fastcall*)(uint64_t);
using HasMotionFn = uint8_t(__fastcall*)(uint64_t, uint32_t);
using SlotsFn = void(__fastcall*)(uint32_t, GameArray*);
using ItemsFn = void(__fastcall*)(uint32_t, uint32_t, GameArray*);
using FreeFn = void(__fastcall*)(void*);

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

// One of the two listing routines into out (at most cap), the game's buffer freed with the game's free. The count, -1
// on a fault (a buffer from a call that faulted is left alone: freeing it could do worse than leaking it).
int guardedList(uintptr_t fn, uintptr_t freeFn, uint32_t ecs, bool items, uint32_t slot, uint32_t* out, int cap) {
    GameArray a = {0, 0, nullptr};
    __try {
        if (items) reinterpret_cast<ItemsFn>(fn)(ecs, slot, &a);
        else reinterpret_cast<SlotsFn>(fn)(ecs, &a);
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        return -1;
    }
    int n = 0;
    bool fault = false;
    __try {
        uint32_t c = a.count < a.cap ? a.count : a.cap;
        if (a.data && pointerLike(reinterpret_cast<uint64_t>(a.data)))
            for (; n < int(c) && n < cap; ++n) out[n] = a.data[n];
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        fault = true;
    }
    if (a.data) {
        __try {
            reinterpret_cast<FreeFn>(freeFn)(a.data);
        } __except (EXCEPTION_EXECUTE_HANDLER) {
            fault = true;
        }
    }
    return fault ? -1 : n;
}
#else  // the simulator, and builds that aren't MSVC: no game code to call
uintptr_t gameFn(uintptr_t, const uint8_t*, size_t) { return 0; }
bool guardedPlayerPed(uint64_t* ped, uint32_t* id) { *ped = 0; *id = 0; return false; }
int guardedStyles(uintptr_t, uintptr_t, uint32_t, uint32_t*, int) { return 0; }
bool guardedSetStyle(uintptr_t, uint64_t, uint32_t) { return false; }
bool guardedResetStyle(uintptr_t, uint64_t) { return false; }
int guardedList(uintptr_t, uintptr_t, uint32_t, bool, uint32_t, uint32_t*, int) { return 0; }
constexpr uintptr_t kGetLocoRva = 0, kSetStyleRva = 0, kResetStyleRva = 0, kHasMotionRva = 0;
constexpr uintptr_t kSlotsRva = 0, kItemsRva = 0, kFreeRva = 0;
const uint8_t kGetLocoSig[1] = {}, kSetStyleSig[1] = {}, kResetStyleSig[1] = {}, kHasMotionSig[1] = {};
const uint8_t kSlotsSig[1] = {}, kItemsSig[1] = {}, kFreeSig[1] = {};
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

// =====================================================================================================================
// Mod Shop. Method: GotTwoApples (src/hook.rs scan_vehicle_lsc_mods, apply_vehicle_lsc_item, max_out_vehicle_lsc_mods):
// the slots the car's kit has and the parts of each, from the game's own listing routines; a part is fitted the way
// worldsmith (core/src/custom.rs) and Kerosene's paint do it: the part in that slot off (the remove-part native), the new
// one on, here with the game's own add routine (vmods::addPart, no kit check: the native fit did nothing in Kerosene's
// tests), checked half a second later. Slot names: GotTwoApples' config/rvas.json veh_mod_categories (each hash is the
// joaat of a short slot name: tracker, engine, bumper_r, wing_mirrors...) and Kerosene's own paint and nitrous slots.
// The parts are bare hashes: Part 1..N, in the kit's order.
// =====================================================================================================================
struct SlotName { uint32_t hash; const char* name; };
constexpr SlotName kSlotNames[] = {
    {0x8CB81681u, "Spoiler"},       {0xE7A4B1F5u, "Front Bumper"},  {0x8D48FD33u, "Rear Bumper"},   {0xA0E3AB7Fu, "Skirts"},
    {0x80116E55u, "Exhaust"},       {0x659DA09Bu, "Bonnet"},        {0xB55E9119u, "Boot"},          {0xBC96A7E5u, "Roof"},
    {0xF7DF3BD4u, "Grille"},        {0x473DDC0Cu, "Splitter"},      {0xEF9F3DC2u, "Wings"},         {0x15C4CA9Bu, "Left Wing"},
    {0x32418394u, "Right Wing"},    {0x87C4912Bu, "Doors"},         {0x661831ADu, "Snorkel"},       {0xA49E0F7Du, "Plaques"},
    {0x02C719ADu, "Alarm"},         {0x805D8F10u, "Livery"},        {0x22C10B34u, "Sticker"},       {0x5FBD8E4Du, "Rims"},
    {0x975AC445u, "Wheels"},        {0x85BE39BEu, "Tyres"},         {0xBF7DCC43u, "Windows"},       {0x1324C9DAu, "Engine"},
    {0x3A25339Au, "Brakes"},        {0xE6DE018Fu, "Suspension"},    {0x03BC4FB4u, "Transmission"},  {0xD418625Eu, "Chassis"},
    {0xF977AF0Du, "Seats"},         {0x172FEB5Au, "Speakers"},      {0x170C3D78u, "Wing Mirrors"},  {0xEE6777A4u, "Aerials"},
    {0x8C570222u, "Tracker"},       {0x6FBC4A1Bu, "Immobilizer"},   {0xCF237743u, "Nitrous"},       {0xFDB508CBu, "Primary Paint"},
    {0x96853611u, "Secondary Paint"}, {0x5A3D8325u, "Third Paint"}, {0x32A87BF6u, "Secondary Paint (2)"},
};
// Max Out: GotTwoApples' list (Engine, Brakes, Transmission, Suspension, Spoiler, Exhaust, Front Bumper, Rear Bumper,
// Hood / Bonnet, Skirts): the last part of each.
constexpr uint32_t kMaxOutSlots[] = {0x1324C9DAu, 0x3A25339Au, 0x03BC4FB4u, 0xE6DE018Fu, 0x8CB81681u,
                                     0x80116E55u, 0xE7A4B1F5u, 0x8D48FD33u, 0x659DA09Bu, 0xA0E3AB7Fu};

const char* slotName(uint32_t h) {
    for (const SlotName& s : kSlotNames) if (s.hash == h) return s.name;
    return nullptr;
}
std::string slotLabel(uint32_t h) {
    const char* n = slotName(h);
    return n ? std::string(n) : util::fmt("Slot %08X", h);
}

struct Slot { uint32_t hash = 0, cur = 0; std::vector<uint32_t> items; };
struct Orig { uint32_t slot = 0, item = 0; };                 // what a slot held before Kerosene first changed it
struct Check { Vehicle v; uint32_t slot = 0, item = 0; double at = 0; };

bool g_shopOff = false;      // a listing faulted: off for this session
bool g_shopSaidSig = false;
int g_shopPage = -1;
Vehicle g_shopCar;           // the car the list is for
std::vector<Slot> g_slots;
std::string g_shopWhy;       // why there's no list
int g_sel[kMaxSlots] = {};   // each slot's row (a fixed array: rows point into it across rebuilds)
Vehicle g_origCar;
std::vector<Orig> g_orig;
std::vector<Check> g_checks;
bool g_saidNoTake = false;   // a part that didn't take: said once per action

bool shopFns(uintptr_t* slots, uintptr_t* items, uintptr_t* freeFn) {
    if (g_shopOff) return false;
    *slots = gameFn(kSlotsRva, kSlotsSig, sizeof kSlotsSig);
    *items = gameFn(kItemsRva, kItemsSig, sizeof kItemsSig);
    *freeFn = gameFn(kFreeRva, kFreeSig, sizeof kFreeSig);
    if (*slots && *items && *freeFn) return true;
    if (!g_shopSaidSig) {
        g_shopSaidSig = true;
        util::log("more_style: mod shop: the game's listing routines aren't where 1.0.2.1 has them: unavailable");
    }
    return false;
}

void shopFault(const char* where) {
    g_shopOff = true;
    util::log("more_style: mod shop: %s faulted: the Mod Shop is off for this session", where);
    util::notify("The Mod Shop faulted and is off until the game restarts");
}

// Reads the slots and parts of the car you're in into g_slots (g_shopWhy says why not).
void scan() {
    g_slots.clear();
    g_shopWhy.clear();
    g_shopCar = Vehicle{};
    uintptr_t fSlots = 0, fItems = 0, fFree = 0;
    if (!shopFns(&fSlots, &fItems, &fFree)) {
        g_shopWhy = g_shopOff ? "Off for this session (it faulted)" : "Needs game build 1.0.2.1";
        return;
    }
    const Vehicle v = game::vehicle();
    if (!v.valid() || !game::exists(v)) {
        g_shopWhy = "Get in a vehicle first";
        return;
    }
    vmods::Info in;
    if (!vmods::inspect(Entity(v), &in) || !in.vehicle || !in.ecs || !in.compC1E) {
        g_shopWhy = "This vehicle has no mod component";
        return;
    }
    uint32_t slots[kMaxSlots];
    const int n = guardedList(fSlots, fFree, in.ecs, false, 0, slots, kMaxSlots);
    if (n < 0) {
        shopFault("the slot list");
        g_shopWhy = "Off for this session (it faulted)";
        return;
    }
    std::vector<uint32_t> buf(kMaxItems);
    for (int i = 0; i < n; ++i) {
        if (!slots[i]) continue;
        const int m = guardedList(fItems, fFree, in.ecs, true, slots[i], buf.data(), kMaxItems);
        if (m < 0) {
            shopFault("the part list");
            g_slots.clear();
            g_shopWhy = "Off for this session (it faulted)";
            return;
        }
        if (m == 0) continue;
        Slot s;
        s.hash = slots[i];
        s.items.assign(buf.begin(), buf.begin() + m);
        vmods::slot(in, s.hash, &s.cur);
        g_slots.push_back(std::move(s));
    }
    // Named slots first, by name; the rest after them, by hash.
    std::stable_sort(g_slots.begin(), g_slots.end(), [](const Slot& a, const Slot& b) {
        const char* na = slotName(a.hash);
        const char* nb = slotName(b.hash);
        if (!na != !nb) return na != nullptr;
        if (na) return std::strcmp(na, nb) < 0;
        return a.hash < b.hash;
    });
    for (size_t i = 0; i < g_slots.size() && i < size_t(kMaxSlots); ++i) {
        const Slot& s = g_slots[i];
        const auto it = std::find(s.items.begin(), s.items.end(), s.cur);
        g_sel[i] = it == s.items.end() ? 0 : int(it - s.items.begin());
    }
    g_shopCar = v;
    if (g_slots.empty()) g_shopWhy = "This vehicle's kit lists no parts";
    util::log("more_style: mod shop: %zu slots with parts (%d listed by the game)", g_slots.size(), n);
}

// Fits item in slot on v: what the slot holds off, the new part on (the game's add routine). 1 fitted (checked
// later), 0 already on, -1 couldn't (why says it).
int fitOne(const Vehicle& v, uint32_t slot, uint32_t item, std::string* why) {
    vmods::Info in;
    if (!vmods::inspect(Entity(v), &in) || !in.vehicle || !in.compC1E) {
        *why = "this vehicle has no mod component";
        return -1;
    }
    uint32_t cur = 0;
    if (!vmods::slot(in, slot, &cur)) {  // what the slot holds must be known: it's taken off first and put back later
        *why = "what this slot holds can't be read";
        return -1;
    }
    if (cur == item) return 0;
    if (cur && !game::nativeOk(kRemovePart)) {  // never a second part on top of the one there
        *why = "the game's remove-part native is unavailable";
        return -1;
    }
    uint64_t def = 0;
    if (!vmods::findItems(&item, 1, &def) || !def) {
        *why = util::fmt("part %08X isn't in the game's item catalog", item);
        return -1;
    }
    if (g_origCar != v) {
        g_origCar = v;
        g_orig.clear();
    }
    bool known = false;
    for (const Orig& o : g_orig) known = known || o.slot == slot;
    if (!known) g_orig.push_back({slot, cur});
    if (cur) vh::invoke<void>(kRemovePart, v, uint64_t(cur));
    if (!vmods::addPart(in, def)) {
        *why = "the game's add routine is unavailable";
        return -1;
    }
    g_checks.push_back({v, slot, item, util::now() + 0.5});
    return 1;
}

Vehicle shopCar() {  // the car you're in, when it's the one listed
    const Vehicle v = game::vehicle();
    if (!v.valid() || !game::exists(v)) {
        util::notify("Get in a vehicle first");
        return Vehicle{};
    }
    if (v != g_shopCar) {
        util::notify("Another vehicle: the list is read again");
        scan();
        ui::refresh();
        return Vehicle{};
    }
    return v;
}

void fitSelected(size_t i) {
    if (i >= g_slots.size() || i >= size_t(kMaxSlots)) return;
    const Vehicle v = shopCar();
    if (!v.valid()) return;
    Slot& s = g_slots[i];
    if (s.items.empty()) return;
    const int k = std::max(0, std::min(g_sel[i], int(s.items.size()) - 1));
    const uint32_t item = s.items[size_t(k)];
    std::string why;
    g_saidNoTake = false;
    const int r = fitOne(v, s.hash, item, &why);
    if (r < 0) return util::notify("%s: %s", slotLabel(s.hash).c_str(), why.c_str());
    if (r == 0) return util::notify("%s: that part is already on", slotLabel(s.hash).c_str());
    s.cur = item;
    util::log("more_style: mod shop: %s (%08X): part %08X", slotLabel(s.hash).c_str(), s.hash, item);
    util::notify("%s: part %d fitted", slotLabel(s.hash).c_str(), k + 1);
}

void maxOut() {
    const Vehicle v = shopCar();
    if (!v.valid()) return;
    int fitted = 0, already = 0, failed = 0;
    std::string why;
    g_saidNoTake = false;
    for (size_t i = 0; i < g_slots.size(); ++i) {
        Slot& s = g_slots[i];
        if (s.items.empty() || std::find(std::begin(kMaxOutSlots), std::end(kMaxOutSlots), s.hash) == std::end(kMaxOutSlots))
            continue;
        const int r = fitOne(v, s.hash, s.items.back(), &why);
        if (r > 0) {
            ++fitted;
            s.cur = s.items.back();
            if (i < size_t(kMaxSlots)) g_sel[i] = int(s.items.size()) - 1;
        } else if (r == 0) {
            ++already;
        } else {
            ++failed;
        }
    }
    if (!fitted && !already && !failed) return util::notify("This vehicle has none of the slots Max Out fits");
    util::log("more_style: mod shop: max out: %d fitted, %d already on, %d refused (%s)", fitted, already, failed, why.c_str());
    if (failed) util::notify("Max Out: %d fitted, %d already on, %d refused (%s)", fitted, already, failed, why.c_str());
    else util::notify("Max Out: %d fitted, %d already on", fitted, already);
}

void putBack() {
    const Vehicle v = game::vehicle();
    if (!v.valid() || !game::exists(v)) return util::notify("Get in a vehicle first");
    if (v != g_origCar || g_orig.empty()) return util::notify("Kerosene hasn't changed this vehicle's parts");
    vmods::Info in;
    if (!vmods::inspect(Entity(v), &in) || !in.vehicle || !in.compC1E) return util::notify("This vehicle has no mod component");
    int back = 0, failed = 0;
    g_saidNoTake = false;
    for (const Orig& o : g_orig) {
        uint32_t cur = 0;
        if (!vmods::slot(in, o.slot, &cur)) { ++failed; continue; }
        if (cur == o.item) continue;
        if (cur && !game::nativeOk(kRemovePart)) { ++failed; continue; }
        if (cur) vh::invoke<void>(kRemovePart, v, uint64_t(cur));
        if (o.item) {
            uint64_t def = 0;
            uint32_t item = o.item;
            if (!vmods::findItems(&item, 1, &def) || !def || !vmods::addPart(in, def)) { ++failed; continue; }
        }
        g_checks.push_back({v, o.slot, o.item, util::now() + 0.5});
        ++back;
    }
    g_orig.clear();
    g_origCar = Vehicle{};
    if (v == g_shopCar) {
        scan();
        ui::refresh();
    }
    if (failed) util::notify("Original parts: %d put back, %d refused", back, failed);
    else util::notify(back ? "Original parts back on" : "The original parts are already on");
}

void shopTick(double now) {
    for (size_t i = 0; i < g_checks.size();) {
        if (now < g_checks[i].at) { ++i; continue; }
        const Check c = g_checks[i];
        g_checks.erase(g_checks.begin() + std::ptrdiff_t(i));
        if (!game::exists(c.v)) continue;
        vmods::Info in;
        uint32_t got = 0;
        if (!vmods::inspect(Entity(c.v), &in) || !vmods::slot(in, c.slot, &got) || got == c.item) continue;
        util::log("more_style: mod shop: part %08X didn't show in slot %08X (it holds %08X)", c.item, c.slot, got);
        if (c.v == g_shopCar)
            for (Slot& s : g_slots) if (s.hash == c.slot) s.cur = got;
        if (!g_saidNoTake) {
            g_saidNoTake = true;
            util::notify("%s: the game didn't take that part", slotLabel(c.slot).c_str());
        }
    }
}

void buildShop(ui::Menu& m) {
    m.action("Refresh", "Reads the slots and parts of the vehicle you're in again.", [] {
        scan();
        ui::refresh();
    });
    m.info("Slots", "The mod slots of the vehicle you're in that have parts in its kit, as the game lists them.", [] {
        return g_shopWhy.empty() ? util::fmt("%zu", g_slots.size()) : i18n::tr(g_shopWhy);
    }).exp();
    if (g_slots.empty()) return;
    m.action("Max Out", "Fits the last part of the kit in Engine, Brakes, Transmission, Suspension, Spoiler, Exhaust, both "
             "bumpers, Bonnet and Skirts (the ones the car has).", [] { maxOut(); }).exp();
    m.action("Put Back Original Parts", "Puts back the parts the vehicle had in each slot before the Mod Shop first changed it "
             "(the last vehicle you changed).", [] { putBack(); }).exp();
    for (size_t i = 0; i < g_slots.size() && i < size_t(kMaxSlots); ++i) {
        const Slot& s = g_slots[i];
        std::vector<std::string> opts;
        opts.reserve(s.items.size());
        for (size_t k = 0; k < s.items.size(); ++k)
            opts.push_back(util::fmt("Part %zu (%08X)%s", k + 1, s.items[k], s.items[k] == s.cur ? " *" : ""));
        m.list(slotLabel(s.hash), &g_sel[i], opts, util::fmt("%zu parts in this vehicle's kit for this slot (* the one on "
               "now). Pick one, then Enter to fit it.", s.items.size()))
            .onEnter([i] { fitSelected(i); })
            .noWrap()
            .noSave()
            .exp();
    }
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

void modShopRows(ui::Menu& m) {
    if (g_shopPage < 0) {
        g_shopPage = ui::create("Mod Shop", "vehicle_modshop");
        ui::get(g_shopPage).remember = false;  // parts aren't options: nothing comes back by itself
        ui::get(g_shopPage).rebuild = [](ui::Menu& p) { buildShop(p); };
    }
    m.link("Mod Shop", g_shopPage, "Every mod slot the vehicle you're in accepts and the parts of its kit for each, as the "
           "game lists them: fit any, Max Out, put the originals back. Game build 1.0.2.1 only.", [] { scan(); })
        .exp();
}

void tick(double now) {
    walkTick(now);
    if (!g_checks.empty()) shopTick(now);
}

void reset() {
    walkReset();
    g_checks.clear();
}

}  // namespace more_style
