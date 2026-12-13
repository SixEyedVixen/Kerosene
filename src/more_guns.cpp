// Kerosene - Weapon Tweaks: Rapid Fire, No Bullet Spread, Gun Light / Laser, Cycle Ammo Type.
//
// These work on the game's memory and call a few of its own routines, so they need game build 1.0.2.1. Every routine is
// checked against the first bytes it has in that build before it's called (a mismatch: the row says unavailable), every
// call and every read or write of game memory is guarded (SEH), and a fault switches that feature off for the session.
// Everything runs on the script fiber (the game's main thread under ViceHook). What was changed is put back when the
// option goes off, and by Turn Everything Off / Unload (reset()).
//
// The methods come from GPL-3.0 mods, each named at its feature: GotTwoApples by TideOPL
// (github.com/TideOPL/GotTwoApples, src/hook.rs, config/rvas.json) and worldsmith by worldsmithh
// (github.com/worldsmithh/WorldSmithTrainerVI, core/src/weapons.rs); see release/THIRD-PARTY.txt. This C++ is
// Kerosene's own, and every address was checked again in the 1.0.2.1 executable:
//
//   0x0081790  item definition by hash: a binary search of the item list on the hash at +0x20 (no lock, no writes)
//   0x11FFE60  weapon definition by hash: that item's +0x28 (the weapon definition, "CWeaponInfo")
//   0x51CADA0  a ped's weapon manager from its entity id (ped +0x9C): a plain component lookup (the same body as
//              0x4F3A1D0, which the game's own "current weapon has component" check 0x08AC060 uses)
//   0x50975B0  the weapon in an attach point of the manager's +0x1410 (attach point 0, the hand), a CWeapon
//   0x5050850  a CWeapon's component by type: walks the list at +0x758 (count +0x754), each one's vtable +0x10
//   0x00B1030  a component's on switch: bit 0 of +0x2C (and 0x40, "changed")
//   0x12E0B90  a CWeapon's ammo type by index into its definition's ammo list (+0x110, count u16 +0x118)
//   0x252A548  the call that gives the spread of a shot (No Bullet Spread)
//   0xAB56E38  the player's ped (heat.cpp's kLocalPlayerRva)
// The game's own flashlight toggle (0x369E2F0) is exactly: manager (0x51CADA0) + 0x1410, current weapon (0x50975B0),
// component 0x0A370096 (0x5050850), its bit 0 flipped through 0x00B1030; Gun Light / Laser does the same with on / off.
#include "kerosene.h"
#include "more_guns.h"

#include <algorithm>
#include <cmath>
#include <cstring>
#include <string>
#include <vector>

namespace more_guns {
namespace {

constexpr uint32_t kUnarmed = 0x5595784Fu;  // GET_CURRENT_PED_WEAPON with empty hands (weapons.cpp)

uint32_t weaponInHand(const Ped& p) {
    alignas(16) uint64_t out[2] = {};
    WEAPON::GET_CURRENT_PED_WEAPON(p, reinterpret_cast<Any>(out), 0, FALSE);
    return uint32_t(out[0]);
}
bool armed(const Ped& p, uint32_t* w) {
    *w = p.valid() ? weaponInHand(p) : 0;
    return *w != 0 && *w != kUnarmed;
}

// ---- the game's routines and layout (build 1.0.2.1) ------------------------------------------------------------------
constexpr uintptr_t kLocalPlayerRva = 0x0AB56E38, kPedIdOff = 0x9C;
constexpr uintptr_t kMgrSlotsOff = 0x1410;                         // the manager's attach points (0x50975B0's rcx)
constexpr uintptr_t kWepItemOff = 0x28, kItemHashOff = 0x20, kItemWepInfoOff = 0x28;
constexpr uintptr_t kWepAmmoOff = 0x18;                            // CWeapon: its CAmmoInfo now
constexpr uintptr_t kWepCompCountOff = 0x754, kWepCompListOff = 0x758;
constexpr uintptr_t kInfoAmmoListOff = 0x110, kInfoAmmoCountOff = 0x118;
constexpr uintptr_t kInfoTimingOff = 0x10;                         // weapon definition +0x10: the firing data
constexpr uintptr_t kTimingOff[4] = {0x160, 0x164, 0x168, 0x16C};  // time between shots (min, max, cache), spin-up
constexpr uintptr_t kCompFlagsOff = 0x2C;
constexpr uint32_t kLightComp = 0x0A370096u;                       // the flashlight / laser component type

struct Fn {
    uintptr_t rva;
    uint8_t sig[24];
};
const Fn kItemInfo = {0x00081790, {0x41, 0x57, 0x41, 0x56, 0x41, 0x54, 0x56, 0x57, 0x53, 0x48, 0x83, 0xEC,
                                   0x28, 0x85, 0xC9, 0x0F, 0x84, 0xF5, 0x00, 0x00, 0x00, 0x48, 0x8B, 0x15}};
const Fn kWeaponInfo = {0x011FFE60, {0x48, 0x83, 0xEC, 0x28, 0xE8, 0x27, 0x19, 0xE8, 0xFE, 0x48, 0x85, 0xC0,
                                     0x74, 0x09, 0x48, 0x8B, 0x40, 0x28, 0x48, 0x83, 0xC4, 0x28, 0xC3, 0x31}};
const Fn kWeaponMgr = {0x051CADA0, {0x89, 0xC8, 0x25, 0x00, 0x00, 0x3E, 0x00, 0x3D, 0x00, 0x00, 0x06, 0x00,
                                    0x75, 0x23, 0x81, 0xE1, 0xFF, 0xFF, 0x01, 0x00, 0x0F, 0xAF, 0x0D, 0x11}};
const Fn kCurWeapon = {0x050975B0, {0x56, 0x57, 0x48, 0x83, 0xEC, 0x28, 0x48, 0x89, 0xCE, 0xE8, 0xC2, 0x00,
                                    0x00, 0x00, 0x48, 0x85, 0xC0, 0x74, 0x6B, 0x48, 0x8B, 0x10, 0x48, 0x89}};
const Fn kGetComp = {0x05050850, {0x41, 0x57, 0x41, 0x56, 0x41, 0x54, 0x56, 0x57, 0x53, 0x48, 0x83, 0xEC,
                                  0x28, 0x85, 0xC9, 0x74, 0x34, 0x41, 0x89, 0xCF, 0x44, 0x89, 0xC6, 0x48}};
const Fn kSetComp = {0x000B1030, {0x8B, 0x41, 0x2C, 0x41, 0x89, 0xC0, 0x41, 0x89, 0xC1, 0x41, 0x80, 0xC9,
                                  0x40, 0x41, 0x30, 0xD0, 0x45, 0x0F, 0xB6, 0xC9, 0x41, 0xF6, 0xC0, 0x01}};
const Fn kSetAmmo = {0x012E0B90, {0x41, 0x57, 0x41, 0x56, 0x41, 0x55, 0x41, 0x54, 0x56, 0x57, 0x55, 0x53,
                                  0x48, 0x81, 0xEC, 0x08, 0x01, 0x00, 0x00, 0x48, 0x8B, 0x41, 0x28, 0x48}};

// No Bullet Spread (worldsmith core/src/weapons.rs: SPREAD_CALL / SPREAD_ORIG / SPREAD_ZERO; the address is withheld
// there, found here by its bytes: the only E8 F3 73 76 FE in .text). In the shot-direction code, the call at 0x252A548
// returns the spread (xmm0) that scales the random offset added to the shot's direction (+0x150); when the shot needs
// none the game skips it with xmm0 = 0 (the vxorps at 0x252A521). The patch puts vxorps xmm0,xmm0,xmm0 there as one
// 5-byte instruction (the 3-byte VEX form C4 E1 78 57 C0, where worldsmith uses C5 F8 57 C0 + nop): no new instruction
// boundary inside the 5 bytes, so putting the call back can never leave a thread on half an instruction. The 8 bytes
// at 0x252A548 are 8-aligned: the patch is one compare-and-swap of that qword. (Shots with flag 0x40 at +0xD8 still
// get the game's fixed minimum of 4 right after it.)
constexpr uintptr_t kSpreadCtxRva = 0x0252A536, kSpreadCallRva = 0x0252A548;
const uint8_t kSpreadCtx[26] = {0x4C, 0x89, 0xE9, 0xC5, 0xF8, 0x28, 0xCF, 0x41, 0x89, 0xC0, 0x4D, 0x89, 0xF9,
                                0xC6, 0x44, 0x24, 0x20, 0x00, 0xE8, 0xF3, 0x73, 0x76, 0xFE, 0xF6, 0x87, 0xD8};
constexpr uint64_t kSpreadOrig = 0xD887F6FE7673F3E8ull;   // E8 F3 73 76 FE | F6 87 D8 (the next instruction's start)
constexpr uint64_t kSpreadZero = 0xD887F6C05778E1C4ull;   // C4 E1 78 57 C0 | F6 87 D8
constexpr uint64_t kSpreadOther = 0xD887F690C057F8C5ull;  // C5 F8 57 C0 90 | F6 87 D8 (worldsmith's patch)

bool supported() { return getGameVersion() == KEROSENE_GAME_BUILD && getGameBase() != nullptr; }

// ---- guarded access (no C++ objects in these functions: SEH rules) ---------------------------------------------------
#if defined(_WIN32) && defined(_MSC_VER)
uintptr_t gameBase() { return reinterpret_cast<uintptr_t>(getGameBase()); }

bool peek(uintptr_t src, void* dst, size_t n) {
    if (src < 0x10000) return false;
    __try {
        memcpy(dst, reinterpret_cast<const void*>(src), n);
        return true;
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        return false;
    }
}
bool swap32(uintptr_t at, uint32_t want, uint32_t put) {  // put only if at still holds want (atomic)
    __try {
        return uint32_t(InterlockedCompareExchange(reinterpret_cast<volatile LONG*>(at), LONG(put), LONG(want))) == want;
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        return false;
    }
}
uintptr_t fnAt(const Fn& f) {  // 0 when the code there isn't the one expected
    __try {
        const uintptr_t base = gameBase();
        if (!base || memcmp(reinterpret_cast<const void*>(base + f.rva), f.sig, sizeof f.sig) != 0) return 0;
        return base + f.rva;
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        return 0;
    }
}
// The calls: false on a fault.
bool callByHash(uintptr_t fn, uint32_t a, uintptr_t* out) {  // uintptr_t fn(uint32_t)
    __try {
        *out = reinterpret_cast<uintptr_t (*)(uint32_t)>(fn)(a);
        return true;
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        return false;
    }
}
bool callCurWeapon(uintptr_t fn, uintptr_t slots, uintptr_t* out) {
    __try {
        *out = reinterpret_cast<uintptr_t (*)(uintptr_t, uint32_t)>(fn)(slots, 0);
        return true;
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        return false;
    }
}
bool callGetComp(uintptr_t fn, uint32_t count, uintptr_t list, uint32_t type, uintptr_t* out) {
    __try {
        *out = reinterpret_cast<uintptr_t (*)(uint32_t, uintptr_t, uint32_t)>(fn)(count, list, type);
        return true;
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        return false;
    }
}
bool callSetComp(uintptr_t fn, uintptr_t comp, uint32_t on) {
    __try {
        reinterpret_cast<void (*)(uintptr_t, uint32_t)>(fn)(comp, on);
        return true;
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        return false;
    }
}
bool callSetAmmo(uintptr_t fn, uintptr_t weapon, uint32_t index) {
    __try {
        reinterpret_cast<void (*)(uintptr_t, uint32_t, uint8_t)>(fn)(weapon, index, 1);
        return true;
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        return false;
    }
}
// One 8-byte compare-and-swap in the game's code: 1 done, 0 the bytes weren't `want`, -1 couldn't write.
int patch64(uintptr_t at, uint64_t want, uint64_t put) {
    if (at & 7) return -1;
    DWORD old = 0, tmp = 0;
    if (!VirtualProtect(reinterpret_cast<void*>(at), 8, PAGE_EXECUTE_READWRITE, &old)) return -1;
    int r = -1;
    __try {
        r = uint64_t(InterlockedCompareExchange64(reinterpret_cast<volatile LONG64*>(at), LONG64(put), LONG64(want))) == want ? 1 : 0;
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        r = -1;
    }
    VirtualProtect(reinterpret_cast<void*>(at), 8, old, &tmp);
    FlushInstructionCache(GetCurrentProcess(), reinterpret_cast<void*>(at), 8);
    return r;
}
bool imageRange(uintptr_t* lo, uintptr_t* hi) {
    const uintptr_t base = gameBase();
    uint32_t pe = 0, size = 0;
    if (!base || !peek(base + 0x3C, &pe, 4) || pe < 0x40 || pe > 0x1000 || !peek(base + pe + 0x18 + 0x38, &size, 4) || !size)
        return false;
    *lo = base;
    *hi = base + size;
    return true;
}
#else
// Simulator: no game memory; every feature here says it's unavailable.
uintptr_t gameBase() { return 0; }
bool peek(uintptr_t, void*, size_t) { return false; }
bool swap32(uintptr_t, uint32_t, uint32_t) { return false; }
uintptr_t fnAt(const Fn&) { return 0; }
bool callByHash(uintptr_t, uint32_t, uintptr_t*) { return false; }
bool callCurWeapon(uintptr_t, uintptr_t, uintptr_t*) { return false; }
bool callGetComp(uintptr_t, uint32_t, uintptr_t, uint32_t, uintptr_t*) { return false; }
bool callSetComp(uintptr_t, uintptr_t, uint32_t) { return false; }
bool callSetAmmo(uintptr_t, uintptr_t, uint32_t) { return false; }
int patch64(uintptr_t, uint64_t, uint64_t) { return -1; }
bool imageRange(uintptr_t*, uintptr_t*) { return false; }
#endif

bool ptrOk(uintptr_t p) { return p >= 0x10000 && p < 0x7FFFFFFF0000ull && (p & 7) == 0; }
uintptr_t readPtr(uintptr_t at) {
    uintptr_t v = 0;
    return peek(at, &v, 8) && ptrOk(v) ? v : 0;
}

// A feature that faulted is off for the rest of the session.
enum Feature { kRapid, kSpread, kLight, kAmmo, kFeatureCount };
bool g_dead[kFeatureCount] = {};
const char* const kFeatureNames[kFeatureCount] = {"Rapid Fire", "No Bullet Spread", "Gun Light / Laser", "Cycle Ammo Type"};
void fault(Feature f, const char* where) {
    if (g_dead[f]) return;
    g_dead[f] = true;
    util::log("more_guns: %s: %s faulted: off for this session", kFeatureNames[f], where);
    util::notify("%s stopped: the game refused it (off until the game restarts)", kFeatureNames[f]);
}

// The weapon definition of a weapon hash (0x11FFE60), 0 if unknown. Its callee (0x0081790) is checked too.
uintptr_t weaponInfo(uint32_t hash, Feature f) {
    if (!hash || g_dead[f] || !supported()) return 0;
    const uintptr_t fn = fnAt(kWeaponInfo);
    if (!fn || !fnAt(kItemInfo)) return 0;
    uintptr_t info = 0;
    if (!callByHash(fn, hash, &info)) { fault(f, "the weapon definition lookup"); return 0; }
    return ptrOk(info) ? info : 0;
}

// The player's CWeapon in hand, only when its item is the weapon `hash` (what GET_CURRENT_PED_WEAPON says): a stale or
// wrong pointer is never handed on. Also gives its weapon definition.
uintptr_t heldWeapon(uint32_t hash, Feature f, uintptr_t* infoOut) {
    if (!hash || g_dead[f] || !supported()) return 0;
    const uintptr_t mgrFn = fnAt(kWeaponMgr), curFn = mgrFn ? fnAt(kCurWeapon) : 0;
    if (!curFn) return 0;
    const uintptr_t ped = readPtr(gameBase() + kLocalPlayerRva);
    uint32_t id = 0;
    if (!ped || !peek(ped + kPedIdOff, &id, 4) || !id) return 0;
    uintptr_t mgr = 0, cur = 0;
    if (!callByHash(mgrFn, id, &mgr)) { fault(f, "the weapon manager lookup"); return 0; }
    if (!ptrOk(mgr)) return 0;
    if (!callCurWeapon(curFn, mgr + kMgrSlotsOff, &cur)) { fault(f, "the current weapon lookup"); return 0; }
    if (!ptrOk(cur)) return 0;
    const uintptr_t item = readPtr(cur + kWepItemOff);
    uint32_t itemHash = 0;
    if (!item || !peek(item + kItemHashOff, &itemHash, 4) || itemHash != hash) return 0;
    const uintptr_t info = readPtr(item + kItemWepInfoOff);
    if (!info) return 0;
    if (infoOut) *infoOut = info;
    return cur;
}

// ---- Rapid Fire -----------------------------------------------------------------------------------------------------
// method: GotTwoApples by TideOPL, src/hook.rs (compute_rapid_fire_timings, read_active_weapon_info_ptr,
// step_rapid_fire_weapon_info, apply_set_rapid_fire; config/rvas.json wep_info_tbs_min_off 0x160 .. spinup 0x16C):
// the held gun's firing data (weapon definition +0x10), time between shots (+0x160, +0x164, +0x168) divided by the
// multiplier (at least 0.03 s; a 0 stays 0) and the spin-up (+0x16C) too, re-applied as the weapon in hand changes;
// every original written back when it goes off. Here the definition is found by the weapon's hash (0x11FFE60) rather
// than through the weapon manager, and each write is a compare-and-swap of the value read, so memory the game has
// since changed is never written. The data belongs to the weapon type: every ped with that gun fires faster too.
struct Timing {
    uintptr_t at;       // the firing data
    uint32_t orig[4];   // the game's values (float bits)
    uint32_t put[4];    // what Kerosene wrote
};
std::vector<Timing> g_timings;
std::vector<uintptr_t> g_badTimings;  // firing data that didn't look like times: left alone
bool g_rapid = false;
float g_rapidMult = 3.0f;
double g_rapidNext = 0;

uint32_t bitsOf(float f) { uint32_t b; memcpy(&b, &f, 4); return b; }
float floatOf(uint32_t b) { float f; memcpy(&f, &b, 4); return f; }

bool plausible(const uint32_t v[4]) {
    bool any = false;
    for (int k = 0; k < 4; ++k) {
        const float f = floatOf(v[k]);
        if (!std::isfinite(f) || f < 0.f || f > (k == 3 ? 10.f : 5.f)) return false;
        if (k < 3 && f > 0.f) any = true;
    }
    return any;
}

void scaled(const uint32_t orig[4], float mult, uint32_t out[4]) {
    const float m = std::max(1.0f, std::min(10.0f, mult));
    for (int k = 0; k < 4; ++k) {
        const float o = floatOf(orig[k]);
        out[k] = o > 0.f ? bitsOf(k < 3 ? std::max(0.03f, o / m) : o / m) : orig[k];
    }
}

// Each field that still holds what Kerosene wrote gets the game's value back (a field the game changed is left).
void restoreTiming(const Timing& t) {
    for (int k = 0; k < 4; ++k)
        if (t.put[k] != t.orig[k]) swap32(t.at + kTimingOff[k], t.put[k], t.orig[k]);
}

// Writes `want` into every field that still holds what Kerosene (or the game) had there. False: the data changed
// (the caller then gives back what was written: t.put always holds what Kerosene last wrote to each field).
bool writeTiming(Timing& t, const uint32_t want[4]) {
    uint32_t now[4] = {};
    for (int k = 0; k < 4; ++k)
        if (!peek(t.at + kTimingOff[k], &now[k], 4) || (now[k] != t.orig[k] && now[k] != t.put[k])) return false;
    for (int k = 0; k < 4; ++k) {
        if (now[k] == want[k]) { t.put[k] = want[k]; continue; }
        if (!swap32(t.at + kTimingOff[k], now[k], want[k])) return false;
        t.put[k] = want[k];
    }
    return true;
}

void rapidRestore() {
    for (const Timing& t : g_timings) restoreTiming(t);
    if (!g_timings.empty()) util::log("more_guns: rapid fire: %zu weapon type(s) given back their timing", g_timings.size());
    g_timings.clear();
}

void rapidTick(double now, const Ped& p) {
    if (now < g_rapidNext) return;
    g_rapidNext = now + 0.1;
    uint32_t w = 0;
    if (!armed(p, &w)) return;
    const uintptr_t info = weaponInfo(w, kRapid);
    const uintptr_t at = info ? readPtr(info + kInfoTimingOff) : 0;
    if (!at || std::find(g_badTimings.begin(), g_badTimings.end(), at) != g_badTimings.end()) return;
    auto it = std::find_if(g_timings.begin(), g_timings.end(), [at](const Timing& t) { return t.at == at; });
    if (it == g_timings.end()) {
        Timing t{at, {}, {}};
        for (int k = 0; k < 4; ++k)
            if (!peek(at + kTimingOff[k], &t.orig[k], 4)) return;
        if (!plausible(t.orig)) {
            g_badTimings.push_back(at);
            util::log("more_guns: rapid fire: weapon %08X: %.3f %.3f %.3f %.3f don't look like times: left alone", w,
                      floatOf(t.orig[0]), floatOf(t.orig[1]), floatOf(t.orig[2]), floatOf(t.orig[3]));
            return util::notify("Rapid Fire: this weapon's timing isn't what was expected, so it's left alone");
        }
        memcpy(t.put, t.orig, sizeof t.put);
        g_timings.push_back(t);
        it = g_timings.end() - 1;
    }
    uint32_t want[4];
    scaled(it->orig, g_rapidMult, want);
    if (memcmp(want, it->put, sizeof want) == 0) return;
    if (!writeTiming(*it, want)) {
        util::log("more_guns: rapid fire: weapon %08X: its timing changed under us: given back and left alone", w);
        restoreTiming(*it);
        g_timings.erase(it);
        g_badTimings.push_back(at);
    }
}

void rapidChanged() {
    if (g_rapid) {
        if (!supported() || !fnAt(kWeaponInfo) || !fnAt(kItemInfo) || g_dead[kRapid]) {
            g_rapid = false;
            return util::notify("Rapid Fire: not available here (game build 1.0.2.1 only)");
        }
        g_rapidNext = 0;
        util::notify("Rapid Fire on: %.1fx (other people's guns of the same type too)", g_rapidMult);
    } else {
        rapidRestore();
    }
}

// ---- No Bullet Spread -----------------------------------------------------------------------------------------------
// method: worldsmith by worldsmithh, core/src/weapons.rs (patch_spread, toggle_spread): the call that gives the spread
// replaced with vxorps xmm0,xmm0,xmm0 + nop (spread 0), only when the bytes are the expected ones; put back when off.
bool g_noSpread = false;
bool g_spreadPatched = false;
uintptr_t g_spreadAt = 0;  // the address patched (kept so DLL detach can put it back without asking ViceHook for the base)

bool spreadContextOk() {
    uint8_t now[sizeof kSpreadCtx] = {};
    return peek(gameBase() + kSpreadCtxRva, now, sizeof now) && memcmp(now, kSpreadCtx, sizeof now) == 0;
}

void spreadOff() {
    if (!g_spreadPatched) return;
    const int r = patch64(g_spreadAt, kSpreadZero, kSpreadOrig);
    g_spreadPatched = false;
    g_spreadAt = 0;
    util::log("more_guns: no spread: call put back (%s)", r == 1 ? "ok" : r == 0 ? "the bytes had changed: left" : "FAILED");
}

void spreadChanged() {
    if (!g_noSpread) return spreadOff();
    if (g_spreadPatched) return;
    if (g_dead[kSpread] || !supported() || !spreadContextOk()) {
        g_noSpread = false;
        uint64_t now = 0;
        if (supported() && peek(gameBase() + kSpreadCallRva, &now, 8) && (now == kSpreadZero || now == kSpreadOther))
            return util::notify("No Bullet Spread: another mod has already done it");
        return util::notify("No Bullet Spread: not available here (game build 1.0.2.1 only)");
    }
    const uintptr_t at = gameBase() + kSpreadCallRva;
    const int r = patch64(at, kSpreadOrig, kSpreadZero);
    if (r != 1) {
        g_noSpread = false;
        if (r < 0) fault(kSpread, "the code patch");
        else util::notify("No Bullet Spread: the game's code changed under us; left alone");
        return;
    }
    g_spreadPatched = true;
    g_spreadAt = at;
    util::log("more_guns: no spread: call at %08X patched", uint32_t(kSpreadCallRva));
    util::notify("No Bullet Spread on");
}

// ---- Gun Light / Laser ----------------------------------------------------------------------------------------------
// method: GotTwoApples by TideOPL, src/hook.rs:22074 (apply_weapon_flashlight): the weapon's flashlight / laser
// component (type 0x0A370096, 0x5050850 on the CWeapon's +0x754 / +0x758) switched with 0x00B1030. The game's own
// toggle (0x369E2F0) does the same for the gun in hand. Here: the gun in your hands, each time you take one out; off puts
// the gun in your hands back the way it was. (GotTwoApples also walks every holstered gun; a holstered gun's light
// isn't seen, so Kerosene leaves them.)
bool g_light = false;
uint32_t g_lightWeapon = 0;   // the weapon in hand it was last applied to
int g_lightTries = 0;         // failed reads of the gun in hand (right after a swap it's often not in the hand yet)
double g_lightNext = 0;
struct LightWas { uint32_t weapon; bool on; };
std::vector<LightWas> g_lightWas;  // each gun's light before Kerosene first switched it

// The light component of the gun in hand (its CWeapon validated), 0 if it has none. -1 on unavailable.
intptr_t lightComp(uint32_t w) {
    if (g_dead[kLight] || !supported()) return -1;
    const uintptr_t getComp = fnAt(kGetComp);
    if (!getComp || !fnAt(kSetComp)) return -1;
    const uintptr_t cur = heldWeapon(w, kLight, nullptr);
    if (!cur) return -1;
    uint32_t count = 0;
    const uintptr_t list = readPtr(cur + kWepCompListOff);
    if (!peek(cur + kWepCompCountOff, &count, 4) || count == 0) return 0;
    if (count > 64 || !list) return -1;
    uintptr_t lo = 0, hi = 0;
    if (!imageRange(&lo, &hi)) return -1;
    for (uint32_t i = 0; i < count; ++i) {  // each one's vtable must be in the game's image: it calls vtable +0x10
        const uintptr_t c = readPtr(list + 8 * i);
        uintptr_t vt = 0;
        if (!c || !peek(c, &vt, 8) || vt < lo || vt + 0x18 > hi) return -1;
    }
    uintptr_t comp = 0;
    if (!callGetComp(getComp, count, list, kLightComp, &comp)) { fault(kLight, "the component lookup"); return -1; }
    return ptrOk(comp) ? intptr_t(comp) : 0;
}

// 1 done, 0 the gun has no light, -1 not available.
int setLight(uint32_t w, bool on, bool remember) {
    const intptr_t c = lightComp(w);
    if (c <= 0) return int(c);
    const uintptr_t comp = uintptr_t(c);
    uint8_t flags = 0;
    if (!peek(comp + kCompFlagsOff, &flags, 1)) return -1;
    if (remember && std::none_of(g_lightWas.begin(), g_lightWas.end(), [w](const LightWas& l) { return l.weapon == w; }))
        g_lightWas.push_back({w, (flags & 1) != 0});
    if (((flags & 1) != 0) == on) return 1;
    if (!callSetComp(fnAt(kSetComp), comp, on ? 1u : 0u)) { fault(kLight, "the switch"); return -1; }
    return 1;
}

void lightTick(double now, const Ped& p) {
    if (now < g_lightNext) return;
    g_lightNext = now + 0.25;
    uint32_t w = 0;
    if (!armed(p, &w)) { g_lightWeapon = 0; g_lightTries = 0; return; }
    if (w == g_lightWeapon) return;
    if (setLight(w, true, true) >= 0 || ++g_lightTries >= 12) {  // done / no light, or given up after 3 s
        g_lightWeapon = w;
        g_lightTries = 0;
    }
}

void lightRestore() {  // the gun in hand back the way it was before Kerosene switched it
    uint32_t w = 0;
    const Ped p = game::me();
    if (armed(p, &w)) {
        for (const LightWas& l : g_lightWas)
            if (l.weapon == w) { setLight(w, l.on, false); break; }
    }
    g_lightWas.clear();
    g_lightWeapon = 0;
    g_lightTries = 0;
}

void lightChanged() {
    if (!g_light) return lightRestore();
    uint32_t w = 0;
    if (!supported() || g_dead[kLight] || !fnAt(kWeaponMgr) || !fnAt(kCurWeapon) || !fnAt(kGetComp) || !fnAt(kSetComp)) {
        g_light = false;
        return util::notify("Gun Light / Laser: not available here (game build 1.0.2.1 only)");
    }
    g_lightTries = 0;
    g_lightNext = 0;
    if (!armed(game::me(), &w)) return util::notify("Gun Light / Laser on: take out a gun with a flashlight or laser");
    const int r = setLight(w, true, true);
    g_lightWeapon = r >= 0 ? w : 0;  // not readable yet: the tick tries again
    if (r == 0) util::notify("This gun has no flashlight or laser (the next one you take out will be lit)");
    else if (r < 0) util::notify("Gun Light / Laser: the gun in your hands couldn't be read");
    else util::notify("Gun Light / Laser on");
}

// ---- Cycle Ammo Type ------------------------------------------------------------------------------------------------
// method: GotTwoApples by TideOPL, src/hook.rs:21192 (apply_cycle_weapon_ammo_type): the weapon definition's ammo list
// (+0x110, count u16 +0x118, as 0x12E0B90 reads them), the CWeapon's ammo now (+0x18), the next one granted, then
// set_weapon_ammo_type_idx (0x12E0B90). Kerosene asks the game first: _SET_AMMO_TYPE_FOR_PED_WEAPON (ViceHook's
// natives.h), with the ammo granted by SET_PED_AMMO_BY_TYPE (weapons.cpp's fillAmmo); the engine routine only when the
// native didn't change it. Each ammo's hash is read the two ways GotTwoApples does (+0x20, and +0x10 -> +0x08); a way
// is used only when it gives the ammo type the game reports for the gun now.
constexpr uint64_t kSetAmmoTypeNative = 0xADC7CC1D3363BC6Cull;
std::string g_ammoText = "-";

struct AmmoList {
    int n = 0;
    uintptr_t info[16] = {};
    uint32_t hash[16] = {};
    bool named = false;  // hash[] holds hashes the game confirmed
};

bool readAmmoList(uintptr_t def, uint32_t current, AmmoList* out) {
    uint16_t n = 0;
    const uintptr_t arr = readPtr(def + kInfoAmmoListOff);
    if (!arr || !peek(def + kInfoAmmoCountOff, &n, 2) || n == 0 || n > 16) return false;
    out->n = n;
    uint32_t a[16] = {}, b[16] = {};
    for (int i = 0; i < n; ++i) {
        out->info[i] = readPtr(arr + 8 * size_t(i));
        if (!out->info[i]) return false;
        peek(out->info[i] + 0x20, &a[i], 4);
        const uintptr_t sub = readPtr(out->info[i] + 0x10);
        if (sub) peek(sub + 0x08, &b[i], 4);
    }
    if (current) {
        if (std::find(a, a + n, current) != a + n) { memcpy(out->hash, a, sizeof a); out->named = true; }
        else if (std::find(b, b + n, current) != b + n) { memcpy(out->hash, b, sizeof b); out->named = true; }
    }
    return true;
}

int indexOf(const AmmoList& l, uintptr_t info, uint32_t hash) {
    for (int i = 0; i < l.n; ++i)
        if ((info && l.info[i] == info) || (!info && l.named && l.hash[i] == hash)) return i;
    return -1;
}

void cycleAmmo() {
    const Ped p = game::me();
    uint32_t w = 0;
    if (!armed(p, &w)) return util::notify("Take out a gun first");
    if (g_dead[kAmmo] || !supported()) return util::notify("Cycle Ammo Type: not available here (game build 1.0.2.1 only)");
    const uintptr_t def = weaponInfo(w, kAmmo);
    const uint32_t before = WEAPON::GET_PED_AMMO_TYPE_FROM_WEAPON(p, w);
    AmmoList l;
    if (!def || !readAmmoList(def, before, &l)) return util::notify("Cycle Ammo Type: this weapon's ammo list couldn't be read");
    if (l.n < 2) { g_ammoText = "1 / 1"; return util::notify("This gun has only one ammo type"); }
    // Where it is now: the CWeapon's own ammo (when it can be read), else the game's answer.
    const uintptr_t cur = heldWeapon(w, kAmmo, nullptr);
    const uintptr_t curAmmo = cur ? readPtr(cur + kWepAmmoOff) : 0;
    int idx = curAmmo ? indexOf(l, curAmmo, 0) : -1;
    if (idx < 0) idx = indexOf(l, 0, before);
    if (idx < 0) {
        util::log("more_guns: ammo: weapon %08X, %d types, current %08X not in the list", w, l.n, before);
        return util::notify("Cycle Ammo Type: the ammo in the gun isn't one of its types; left alone");
    }
    const int next = (idx + 1) % l.n;
    const uint32_t nextHash = l.named ? l.hash[next] : 0;
    if (nextHash && WEAPON::GET_PED_AMMO_BY_TYPE(p, nextHash) < 30) WEAPON::SET_PED_AMMO_BY_TYPE(p, nextHash, 240, 0);
    auto nowIdx = [&]() {
        const uintptr_t a = cur ? readPtr(cur + kWepAmmoOff) : 0;
        int i = a ? indexOf(l, a, 0) : -1;
        if (i < 0) i = indexOf(l, 0, WEAPON::GET_PED_AMMO_TYPE_FROM_WEAPON(p, w));
        return i;
    };
    const char* how = "the game";
    if (nextHash && game::nativeOk(kSetAmmoTypeNative)) WEAPON::_SET_AMMO_TYPE_FOR_PED_WEAPON(p, w, nextHash);
    int after = nowIdx();
    // The engine route: the CWeapon validated again (the natives above may have changed the gun), an index in its list.
    if (after != next && cur && fnAt(kSetAmmo) && heldWeapon(w, kAmmo, nullptr) == cur) {
        if (!callSetAmmo(fnAt(kSetAmmo), cur, uint32_t(next))) return fault(kAmmo, "the ammo switch");
        how = "the weapon";
        after = nowIdx();
    }
    util::log("more_guns: ammo: weapon %08X: type %d -> %d of %d (%08X), now %d (%s)", w, idx + 1, next + 1, l.n, nextHash,
              after + 1, how);
    g_ammoText = util::fmt("%d / %d", (after >= 0 ? after : idx) + 1, l.n);
    if (after == next) util::notify("Ammo type %d of %d", next + 1, l.n);
    else util::notify("The game kept ammo type %d of %d (you may need that ammo)", idx + 1, l.n);
}

std::string ammoInfo() { return g_ammoText; }

}  // namespace

void tick(double now) {
    if (!g_rapid && !g_light) return;
    const Ped p = game::me();
    if (!p.valid()) return;
    if (g_rapid) {
        if (g_dead[kRapid]) { g_rapid = false; rapidRestore(); }
        else rapidTick(now, p);
    }
    if (g_light) {
        if (g_dead[kLight]) { g_light = false; g_lightWas.clear(); }
        else lightTick(now, p);
    }
}

void reset() {
    if (g_rapid || !g_timings.empty()) rapidRestore();
    g_rapid = false;
    g_noSpread = false;
    spreadOff();
    if (g_light) lightRestore();
    g_light = false;
    g_lightWas.clear();
    g_lightWeapon = 0;
    g_lightTries = 0;
}

void rows(ui::Menu& m) {
    static int page = -1;
    if (page < 0) {
        page = ui::create("Weapon Tweaks", "weapon_tweaks");
        ui::get(page)
            .toggle("Rapid Fire", &g_rapid,
                    "The gun in your hands fires faster (the Rapid Fire Speed below). The timing belongs to the weapon type, "
                    "so NPCs with the same gun fire faster too while it's on. Off puts every gun's timing back. "
                    "Game build 1.0.2.1 only.", [] { rapidChanged(); }).exp().noSave()
            .real("Rapid Fire Speed", &g_rapidMult, 1.5f, 10.f, 0.5f, "%.1fx",
                  "How many times faster Rapid Fire makes a gun fire (the shortest gap between shots is 0.03 s). Applied to "
                  "the gun in your hands at once.", [] { g_rapidNext = 0; }).exp()
            .toggle("No Bullet Spread", &g_noSpread,
                    "Shots go where the crosshair points: the random spread of each shot is taken away. It changes the game's shot code for every shooter, so NPC "
                    "shots lose their spread too. Off puts the game's code back. Game build 1.0.2.1 only.",
                    [] { spreadChanged(); }).exp().noSave()
            .toggle("Gun Light / Laser", &g_light,
                    "Switches on the flashlight or laser of each gun you take out, if it has one. Off puts the gun in your "
                    "hands back the way it was. Game build 1.0.2.1 only.", [] { lightChanged(); }).exp().noSave()
            .action("Cycle Ammo Type", "Switches the gun in your hands to its next ammo type (standard, express, hollow "
                    "point, armor piercing: the ones that gun has) and gives you some of that ammo so the switch takes. "
                    "Game build 1.0.2.1 only.", [] { cycleAmmo(); }).exp()
            .val([] { return ammoInfo(); });
    }
    m.link("Weapon Tweaks", page, "Rapid fire, no bullet spread, the gun's light or laser, its ammo type.").exp();
}

namespace {
// DLL detach (ViceHook's Insert reload, or the game closing): the code patch and the weapon timings outlive Kerosene.asi
// otherwise. The reloaded copy would then see its own patch as "another mod's" and could never take it off, and Rapid
// Fire would take the faster timings as the game's and divide them again (never put back until the game restarts).
// This object's destructor runs from the CRT's DLL_PROCESS_DETACH, after DllMain: no natives, no ViceHook calls, no log,
// only the guarded compare-and-swaps of what this copy wrote. It is defined last and initialized dynamically (its
// constructor isn't constexpr), so it is destroyed before g_timings and the other globals of this file.
void detachRestore() {
    for (const Timing& t : g_timings) restoreTiming(t);
    g_timings.clear();
    if (g_spreadPatched && g_spreadAt) patch64(g_spreadAt, kSpreadZero, kSpreadOrig);
    g_spreadPatched = false;
    g_spreadAt = 0;
}
struct DetachGuard {
    DetachGuard() {}
    ~DetachGuard() { detachRestore(); }
};
DetachGuard g_detachGuard;
}  // namespace

}  // namespace more_guns
