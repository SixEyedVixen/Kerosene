// Kerosene - map and money options that work on the game's memory: the map waypoint (set it anywhere, clear it), teleport
// to the nearest map blip, and lifting the $20,000 cash-on-hand cap.
//
// The methods come from GPL-3.0 mods, each named at its feature: GotTwoApples by TideOPL (github.com/TideOPL/GotTwoApples)
// and worldsmith by worldsmithh (github.com/worldsmithh/WorldSmithTrainerVI, "worldsmith by worldsmithh"); see
// release/THIRD-PARTY.txt. This C++ is Kerosene's own, and so is the part worldsmith withholds (the cash definition's slot
// table offsets), found in the game's code (below).
//
// Every address was checked against game_scarlett_master.exe 1.0.2.1 (PE timestamp 0x6AF783D4). Before anything is read
// or called, the build must be that one AND the code at each address must start with the bytes recorded here (the bytes
// that hold the global's address and the offsets this file reads). Every read, write and call is under SEH; a fault
// switches that feature off for the session. Engine routines are only called from the UI fiber (the game's main thread).
#include "kerosene.h"
#include "more_mapmoney.h"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstring>
#include <string>
#include <vector>

namespace more_mapmoney {
namespace {

bool finiteXY(float x, float y) { return std::isfinite(x) && std::isfinite(y) && std::fabs(x) < 20000.f && std::fabs(y) < 20000.f; }

struct Sig {
    uint32_t rva;
    uint8_t n;
    uint8_t b[64];
};

// ---- Waypoint (GotTwoApples, src/hook.rs apply_set_new_waypoint / apply_clear_waypoint) -------------------------------
// set_new_waypoint 0x02761060 (pos*, pos2*, float radius, uint8 use_pos2, uint32 flags, uint32 source): pos and pos2 are
// 16-byte aligned vec4s (read with vmovaps), the game's own call (0x026500A1) passes (pos, zero, radius, 0, 1, 2), as
// GotTwoApples does with radius 60. Source 2 always replaces the waypoint there is. set_waypoint_off 0x02761170
// (uint32 source): 2 always clears (it also clears the route bit 0x400 of the waypoint blip, +0xB0, see the blips below).
// Clear Waypoint asks the native SET_WAYPOINT_OFF first and only calls the routine when the waypoint is still on.
constexpr uint32_t kSetWaypointRva = 0x02761060, kWaypointOffRva = 0x02761170;
const Sig kWaypointSigs[] = {
    {kSetWaypointRva, 24, {0x41, 0x56, 0x56, 0x57, 0x55, 0x53, 0x48, 0x83, 0xEC, 0x50, 0xC5, 0xF8,
                           0x29, 0x74, 0x24, 0x40, 0x8B, 0xAC, 0x24, 0xA8, 0x00, 0x00, 0x00, 0x8A}},
    {kWaypointOffRva, 24, {0x56, 0x57, 0x48, 0x83, 0xEC, 0x28, 0x80, 0x3D, 0xD0, 0x6B, 0x67, 0x07,
                           0x01, 0x0F, 0x85, 0x4E, 0x01, 0x00, 0x00, 0x83, 0xF9, 0x02, 0x74, 0x0D}},
};
using SetWaypointFn = void(__fastcall*)(const float* pos, const float* pos2, float radius, uint8_t usePos2, uint32_t flags, uint32_t source);
using WaypointOffFn = void(__fastcall*)(uint32_t source);

// ---- Map blips (GotTwoApples, src/trainer.rs find_nearest_poi_blip) ----------------------------------------------------
// The blip pool's pointer is at 0x09E576C8: +0x00 storage, +0x08 element size (u32), +0x0C slot count (u32), +0x28 the
// per-slot flags (u32 each), +0x30 the "in use" mask (u32). A slot is in use when (flags & mask) == mask (the game's own
// test: andn ... jne free, 0x03EA0563); its blip is storage + index * size. The game counts a blip as there when its byte
// at +0xC1 is above 3 (0x03EA0586); +0x20 is its position (vec4, read at 0x03EB1503); bit 0x400 of the u16 at +0xB0 marks
// the waypoint's own route blip (set_waypoint_off clears it, 0x027611BF). Read only.
constexpr uint32_t kBlipPoolRva = 0x09E576C8;
const Sig kBlipSigs[] = {
    // 0x03EA0550: mov rax,[pool]; ... mov rdx,[rax+28h]; mov edx,[rdx+rcx*4]; andn r8d,edx,[rax+30h]; ... rdx,[rax];
    // imul ecx,[rax+8]; cmp byte [rdx+rcx+0C1h],3
    {0x03EA0550, 64, {0x48, 0x8B, 0x05, 0x71, 0x71, 0xFB, 0x05, 0x89, 0xF1, 0xC1, 0xE9, 0x08, 0x48, 0x8B, 0x50, 0x28,
                      0x8B, 0x14, 0x8A, 0xC4, 0x62, 0x68, 0xF2, 0x40, 0x30, 0x75, 0x25, 0xC1, 0xE6, 0x18, 0x31, 0xF2,
                      0xF7, 0xC2, 0x00, 0x00, 0x00, 0x7F, 0x75, 0x18, 0x48, 0x8B, 0x10, 0x48, 0x85, 0xD2, 0x74, 0x10,
                      0x0F, 0xAF, 0x48, 0x08, 0xB0, 0x01, 0x80, 0xBC, 0x0A, 0xC1, 0x00, 0x00, 0x00, 0x03, 0x77, 0x02}},
    // 0x01744979: mov rax,[pool]; cmp dword [rax+0Ch],0 (the slot count)
    {0x01744979, 11, {0x48, 0x8B, 0x05, 0x48, 0x2D, 0x71, 0x08, 0x83, 0x78, 0x0C, 0x00}},
    // 0x03EB14EB: the blip's position, vmovaps xmm0,[rcx+rax+20h]
    {0x03EB14EB, 34, {0x49, 0x8B, 0x09, 0x48, 0x85, 0xC9, 0x74, 0xF7, 0x41, 0x0F, 0xAF, 0x41, 0x08, 0x4C, 0x8B, 0x8C, 0x01,
                      0x10, 0x01, 0x00, 0x00, 0x4D, 0x89, 0x08, 0xC5, 0xF8, 0x28, 0x44, 0x01, 0x20, 0xC5, 0xF8, 0x29, 0x02}},
};
constexpr size_t kBlipPos = 0x20, kBlipFlags = 0xB0, kBlipState = 0xC1;
constexpr uint16_t kRouteBlip = 0x0400;

// ---- Cash cap (worldsmith, core/src/wallet.rs; the slot-table offsets found here) ---------------------------------------
// worldsmith: the cash item's definition is item_def(item_db, 0x7C407083) (item_db 0x0ABB75A0, item_def 0x00B1ED80, both
// from worldsmith's public data); in its slot table find slot 0xF8248DC6, whose i64 maximum is 20000; write 0x7FFFFFFF;
// check every second; write 20000 back when off. The table's offsets are withheld (private.tsv), so they were read out of
// the game's code: item_def (0x00B1ED80) searches item_db's records (+0x58 pointer, +0x60 u16 count, 0x68 bytes each,
// sorted by the u32 hash at +0) and returns record + 8. Every caller that reads the capacity then does
// movzx [def+48h] (u16 count) / mov [def+40h] (table) and walks 16-byte entries: i64 maximum at +0 (-1 for none), u32 slot
// hash at +8, 0xD7E2D44A the default slot (0x02EB6C56, 0x0288B4F4, 0x01729794: the last clamps an amount to that maximum).
// Kerosene does item_def's search itself (reads only: no call), and writes the one i64 with a compare-and-swap.
// menyoo-dx12 (CHANGELOG) also patches save loading so a balance above the cap survives a load; that part isn't here:
// a save made above $20,000 is untested.
constexpr uint32_t kItemDbRva = 0x0ABB75A0;
constexpr uint32_t kCashItem = 0x7C407083u, kCashSlot = 0xF8248DC6u;
constexpr int64_t kStockCap = 20000, kRaisedCap = 0x7FFFFFFF;
constexpr size_t kDbRecords = 0x58, kDbCount = 0x60, kRecordSize = 0x68, kRecordDef = 0x08;
constexpr size_t kDefSlotTable = 0x40, kDefSlotCount = 0x48, kSlotEntrySize = 0x10, kSlotEntryHash = 0x08;
const Sig kCapSigs[] = {
    // 0x00B1ED07: mov rcx,[item_db]; mov edx,ebp; call item_def
    {0x00B1ED07, 14, {0x48, 0x8B, 0x0D, 0x92, 0x88, 0x09, 0x0A, 0x89, 0xEA, 0xE8, 0x6B, 0x00, 0x00, 0x00}},
    // item_def's start (0x00B1ED80)
    {0x00B1ED80, 16, {0x56, 0x57, 0x48, 0x83, 0xEC, 0x28, 0x89, 0xD6, 0x48, 0x89, 0xCF, 0xE8, 0x80, 0xFB, 0xE1, 0xFF}},
    // 0x00B1EDAC: movzx ecx,word [rdi+60h]; ... mov rdx,[rdi+58h]; ... imul r10,r8,68h; cmp [rax+r10],esi
    {0x00B1EDAC, 32, {0x0F, 0xB7, 0x4F, 0x60, 0x48, 0x85, 0xC9, 0x74, 0x43, 0x48, 0x8B, 0x57, 0x58, 0x49, 0x89, 0xC9,
                      0x49, 0x89, 0xC8, 0x48, 0x89, 0xD0, 0x49, 0xD1, 0xE8, 0x4D, 0x6B, 0xD0, 0x68, 0x42, 0x39, 0x34}},
    // 0x02EB6C56: movzx ecx,word [rax+48h]; ... mov rax,[rax+40h]; ... mov edx,[rax+8]; cmp edx,0D7E2D44Ah
    {0x02EB6C56, 24, {0x0F, 0xB7, 0x48, 0x48, 0x48, 0x85, 0xC9, 0x74, 0x23, 0x48, 0x8B, 0x40, 0x40, 0x31, 0xFF, 0x8B,
                      0x50, 0x08, 0x81, 0xFA, 0x4A, 0xD4, 0xE2, 0xD7}},
};

#if defined(_WIN32) && defined(_MSC_VER)
// ---- guarded memory and calls: no C++ objects in these functions (SEH rules) -------------------------------------------
bool sigMatches(uintptr_t at, const uint8_t* b, size_t n) {
    __try {
        return memcmp(reinterpret_cast<const void*>(at), b, n) == 0;
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        return false;
    }
}
bool peek(uintptr_t at, void* out, size_t n) {
    if (at < 0x10000) return false;
    __try {
        memcpy(out, reinterpret_cast<const void*>(at), n);
        return true;
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        return false;
    }
}
// Writes put only if at still holds want. 1 written, 0 it held something else, -1 fault.
int swap64(uintptr_t at, int64_t want, int64_t put) {
    if (at < 0x10000 || (at & 7)) return 0;  // never handed a misaligned entry (capTick checks)
    __try {
        return InterlockedCompareExchange64(reinterpret_cast<volatile LONG64*>(at), put, want) == want ? 1 : 0;
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        return -1;
    }
}
bool writableMem(uintptr_t at, size_t n) {
    MEMORY_BASIC_INFORMATION mi{};
    if (!VirtualQuery(reinterpret_cast<const void*>(at), &mi, sizeof mi)) return false;
    const uintptr_t end = reinterpret_cast<uintptr_t>(mi.BaseAddress) + mi.RegionSize;
    return mi.State == MEM_COMMIT && !(mi.Protect & (PAGE_GUARD | PAGE_NOACCESS)) &&
           (mi.Protect & (PAGE_READWRITE | PAGE_EXECUTE_READWRITE)) && at + n <= end;
}

bool callSetWaypoint(uintptr_t fn, float x, float y, float z) {
    alignas(16) float pos[4] = {x, y, z, 0.f};
    alignas(16) float none[4] = {0.f, 0.f, 0.f, 0.f};
    __try {
        reinterpret_cast<SetWaypointFn>(fn)(pos, none, 60.0f, 0, 1, 2);
        return true;
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        return false;
    }
}
bool callWaypointOff(uintptr_t fn) {
    __try {
        reinterpret_cast<WaypointOffFn>(fn)(2);
        return true;
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        return false;
    }
}

struct BlipHit {
    float x, y, z, dist;
    int found, used;
};
// The nearest blip 25 m .. 15 km from (ox, oy) in 2D, not the waypoint's route blip. False on a fault.
bool walkBlips(uintptr_t poolPtr, float ox, float oy, BlipHit* out) {
    out->found = 0;
    out->used = 0;
    out->dist = 1e30f;
    __try {
        const uintptr_t pool = *reinterpret_cast<const uintptr_t*>(poolPtr);
        if (pool < 0x10000) return true;
        const uintptr_t storage = *reinterpret_cast<const uintptr_t*>(pool + 0x00);
        const uint32_t size = *reinterpret_cast<const uint32_t*>(pool + 0x08);
        const uint32_t count = *reinterpret_cast<const uint32_t*>(pool + 0x0C);
        const uintptr_t flags = *reinterpret_cast<const uintptr_t*>(pool + 0x28);
        const uint32_t mask = *reinterpret_cast<const uint32_t*>(pool + 0x30);
        if (storage < 0x10000 || flags < 0x10000 || size < 0xD0 || size > 4096 || count == 0 || count > 16384) return true;
        for (uint32_t i = 0; i < count; ++i) {
            const uint32_t fl = reinterpret_cast<const uint32_t*>(flags)[i];
            if (mask ? (fl & mask) != mask : fl == 0) continue;
            const uintptr_t b = storage + uintptr_t(i) * size;
            if (*reinterpret_cast<const uint8_t*>(b + kBlipState) <= 3) continue;
            if (*reinterpret_cast<const uint16_t*>(b + kBlipFlags) & kRouteBlip) continue;
            const float* p = reinterpret_cast<const float*>(b + kBlipPos);
            const float x = p[0], y = p[1], z = p[2];
            if (!std::isfinite(x) || !std::isfinite(y) || !std::isfinite(z) || std::fabs(x) >= 20000.f || std::fabs(y) >= 20000.f ||
                (std::fabs(x) <= 1.f && std::fabs(y) <= 1.f))
                continue;
            ++out->used;
            const float d = std::sqrt((x - ox) * (x - ox) + (y - oy) * (y - oy));
            if (d < 25.f || d > 15000.f || d >= out->dist) continue;
            out->x = x;
            out->y = y;
            out->z = z;
            out->dist = d;
            out->found = 1;
        }
        return true;
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        return false;
    }
}

// item_def's search (0x00B1ED80), read only: the definition (record + 8) of item `hash`, 0 when there is none.
// The cash slot's entry in its slot table, 0 when there is none. -1 on a fault.
intptr_t findCashEntry(uintptr_t dbPtr) {
    __try {
        const uintptr_t db = *reinterpret_cast<const uintptr_t*>(dbPtr);
        if (db < 0x10000) return 0;
        const uintptr_t recs = *reinterpret_cast<const uintptr_t*>(db + kDbRecords);
        const size_t n = *reinterpret_cast<const uint16_t*>(db + kDbCount);
        if (recs < 0x10000 || n == 0) return 0;
        size_t lo = 0, len = n;  // lower_bound on the sorted hashes, as the game does
        while (len > 0) {
            const size_t half = len / 2;
            if (*reinterpret_cast<const uint32_t*>(recs + (lo + half) * kRecordSize) < kCashItem) {
                lo += half + 1;
                len -= half + 1;
            } else {
                len = half;
            }
        }
        if (lo >= n) return 0;
        const uintptr_t rec = recs + lo * kRecordSize;
        if (*reinterpret_cast<const uint32_t*>(rec) != kCashItem) return 0;
        const uintptr_t def = rec + kRecordDef;
        const uintptr_t table = *reinterpret_cast<const uintptr_t*>(def + kDefSlotTable);
        const size_t slots = *reinterpret_cast<const uint16_t*>(def + kDefSlotCount);
        if (table < 0x10000 || slots == 0 || slots > 64) return 0;
        for (size_t i = 0; i < slots; ++i) {
            const uintptr_t e = table + i * kSlotEntrySize;
            if (*reinterpret_cast<const uint32_t*>(e + kSlotEntryHash) == kCashSlot) return intptr_t(e);
        }
        return 0;
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        return -1;
    }
}
#else
// The simulator and builds that aren't MSVC: nothing here touches the game.
bool sigMatches(uintptr_t, const uint8_t*, size_t) { return false; }
bool peek(uintptr_t, void*, size_t) { return false; }
int swap64(uintptr_t, int64_t, int64_t) { return -1; }
bool writableMem(uintptr_t, size_t) { return false; }
bool callSetWaypoint(uintptr_t, float, float, float) { return false; }
bool callWaypointOff(uintptr_t) { return false; }
struct BlipHit { float x, y, z, dist; int found, used; };
bool walkBlips(uintptr_t, float, float, BlipHit* out) { out->found = out->used = 0; return false; }
intptr_t findCashEntry(uintptr_t) { return -1; }
#endif

// ---- the checks: this build, and the bytes at each address --------------------------------------------------------------
uintptr_t gameBase() {
    if (getGameVersion() != KEROSENE_GAME_BUILD) return 0;
    return reinterpret_cast<uintptr_t>(getGameBase());
}
// 1 usable, -1 not (the reason in *why). Checked once.
int checkSigs(const Sig* sigs, size_t n, const char* what, std::string* why) {
    const uintptr_t base = gameBase();
    if (!base) {
        *why = "needs game build 1.0.2.1";
        util::log("more_mapmoney: %s: off, not game build 1.0.2.1", what);
        return -1;
    }
    for (size_t i = 0; i < n; ++i) {
        if (!sigMatches(base + sigs[i].rva, sigs[i].b, sigs[i].n)) {
            *why = "the game's code isn't the expected one";
            util::log("more_mapmoney: %s: off, the bytes at RVA %08X don't match", what, unsigned(sigs[i].rva));
            return -1;
        }
    }
    util::log("more_mapmoney: %s: signatures match", what);
    return 1;
}

int g_wpState = 0, g_blipState = 0, g_capState = 0;  // 0 not checked, 1 usable, -1 not usable (or faulted: off for the session)
std::string g_wpWhy, g_blipWhy, g_capWhy;

bool waypointOk() {
    if (!g_wpState) g_wpState = checkSigs(kWaypointSigs, sizeof kWaypointSigs / sizeof *kWaypointSigs, "waypoint", &g_wpWhy);
    return g_wpState > 0;
}
bool blipsOk() {
    if (!g_blipState) g_blipState = checkSigs(kBlipSigs, sizeof kBlipSigs / sizeof *kBlipSigs, "map blips", &g_blipWhy);
    return g_blipState > 0;
}
bool capOk() {
    if (!g_capState) g_capState = checkSigs(kCapSigs, sizeof kCapSigs / sizeof *kCapSigs, "cash cap", &g_capWhy);
    return g_capState > 0;
}
void fault(int* state, std::string* why, const char* what) {
    *state = -1;
    *why = "switched off after a fault";
    util::log("more_mapmoney: %s faulted: off for this session", what);
}

// ---- Waypoint ---------------------------------------------------------------------------------------------------------------
int g_ahead = 1;
const float kAheadM[] = {250.f, 500.f, 1000.f, 2000.f, 5000.f};
int g_savedMenu = -1;

bool waypointOn() { return HUD::IS_WAYPOINT_ACTIVE() != FALSE; }

void setWaypoint(float x, float y, float z, const std::string& label) {
    if (!waypointOk()) return util::notify("Set Waypoint isn't available: %s", g_wpWhy.c_str());
    if (!finiteXY(x, y)) return util::notify("That spot is off the map");
    if (!std::isfinite(z)) z = 0.f;
    if (!callSetWaypoint(gameBase() + kSetWaypointRva, x, y, z)) {
        fault(&g_wpState, &g_wpWhy, "set_new_waypoint");
        return util::notify("Setting the waypoint faulted: the waypoint options are off until you restart");
    }
    util::log("more_mapmoney: waypoint set at %.1f %.1f %.1f (%s)", x, y, z, label.c_str());
    if (waypointOn() && more_tpweap::autoWaypointOn())  // its tick sees the new waypoint and takes you there
        util::notify("Waypoint set: %s (Auto-Teleport to Waypoint is on: it takes you there)", label.c_str());
    else if (waypointOn()) util::notify("Waypoint set: %s", label.c_str());
    else util::notify("The game didn't take the waypoint (%s)", label.c_str());
}

void setAhead() {
    const Entity e = game::mover();
    if (!game::exists(e)) return util::notify("No player character right now");
    const Vector3 at = game::coords(e);
    Vector3 f = ENTITY::GET_ENTITY_FORWARD_VECTOR(e);
    float l = std::hypot(f.x, f.y);
    if (!std::isfinite(l) || l < 0.01f) {  // no usable forward vector: from the heading (radians; forward is (-sin h, cos h))
        const float h = game::heading(e);
        f = game::vec(-std::sin(h), std::cos(h), 0.f);
        l = 1.f;
    }
    const float d = kAheadM[std::max(0, std::min(g_ahead, int(sizeof kAheadM / sizeof *kAheadM) - 1))];
    setWaypoint(at.x + f.x / l * d, at.y + f.y / l * d, at.z,
                d < 1000.f ? util::fmt("%.0f m ahead", d) : util::fmt("%.0f km ahead", d / 1000.f));
}

bool parseXY(const std::string& s, float* x, float* y) {
    std::string t = s;
    std::replace(t.begin(), t.end(), ',', ' ');
    return sscanf(t.c_str(), "%f %f", x, y) == 2 && finiteXY(*x, *y);
}

void clearWaypoint() {
    if (!waypointOn()) return util::notify("No waypoint set");
    HUD::SET_WAYPOINT_OFF();
    if (waypointOn() && waypointOk()) {  // the native didn't take it: the game's own clear
        if (!callWaypointOff(gameBase() + kWaypointOffRva)) {
            fault(&g_wpState, &g_wpWhy, "set_waypoint_off");
            return util::notify("Clearing the waypoint faulted: the waypoint options are off until you restart");
        }
    }
    util::notify(waypointOn() ? "The waypoint is still on" : "Waypoint cleared");
}

// ---- Teleport to Nearest Map Blip ------------------------------------------------------------------------------------------
void toNearestBlip() {
    if (!blipsOk()) return util::notify("Not available: %s", g_blipWhy.c_str());
    if (teleport::busy()) return util::notify("Still teleporting");
    if (freecam::active()) return util::notify("Turn the freecam off first");
    const Entity me = game::mover();
    if (!game::exists(me)) return util::notify("No player character right now");
    const Vector3 at = game::coords(me);
    BlipHit h{};
    if (!walkBlips(gameBase() + kBlipPoolRva, at.x, at.y, &h)) {
        fault(&g_blipState, &g_blipWhy, "the blip pool walk");
        return util::notify("Reading the map blips faulted: this option is off until you restart");
    }
    if (!h.found) return util::notify("No map blip between 25 m and 15 km (%d on the map)", h.used);
    util::log("more_mapmoney: nearest blip of %d at %.1f %.1f %.1f, %.0f m", h.used, h.x, h.y, h.z, h.dist);
    teleport::Request r;
    r.to = game::vec(h.x, h.y, h.z);
    r.mode = teleport::Mode::Ground;  // z is the height hint: tried first, then the ground there
    r.label = h.dist < 1000.f ? util::fmt("the nearest map blip (%.0f m)", h.dist) : util::fmt("the nearest map blip (%.1f km)", h.dist / 1000.f);
    teleport::go(r);
}

// ---- Lift the $20,000 Cash Cap -------------------------------------------------------------------------------------------
bool g_capLift = false;
uintptr_t g_capAt = 0;  // the entry raised (0: none): only it is ever written back
double g_capNext = 0;
bool g_capSaid = false;

// True when the entry raised was put back to $20,000 (or nothing was raised).
bool capRestore() {
    if (!g_capAt) return true;
    const uintptr_t at = g_capAt;
    g_capAt = 0;
    uint32_t hash = 0;
    if (!peek(at + kSlotEntryHash, &hash, 4)) {
        fault(&g_capState, &g_capWhy, "the cap write-back read");
        return false;
    }
    const int r = hash == kCashSlot ? swap64(at, kRaisedCap, kStockCap) : 0;
    if (r < 0) fault(&g_capState, &g_capWhy, "the cap write-back");
    util::log("more_mapmoney: cash cap %s", r > 0 ? "back to $20,000" : "not written back (the entry changed)");
    return r > 0;
}

// Once a second while on: find the cash slot's entry (the game may reload the definition) and raise it from $20,000.
void capTick() {
    if (!capOk()) {
        g_capLift = false;
        return;
    }
    const intptr_t e = findCashEntry(gameBase() + kItemDbRva);
    if (e < 0) {
        g_capLift = false;
        capRestore();  // the entry raised, if any, put back first (checked and compare-and-swapped, under SEH)
        fault(&g_capState, &g_capWhy, "the cash definition read");
        return util::notify("Reading the cash definition faulted: the cap stays at $20,000 until you restart");
    }
    if (!e) {
        if (!g_capSaid) util::log("more_mapmoney: the cash slot's entry isn't there (yet): cap left alone");
        g_capSaid = true;
        return;
    }
    const uintptr_t at = uintptr_t(e);
    if (g_capAt && g_capAt != at) {
        util::log("more_mapmoney: the cash definition moved: the old entry is left alone");
        g_capAt = 0;
    }
    int64_t now = 0;
    if (!peek(at, &now, 8)) {
        g_capLift = false;
        capRestore();
        fault(&g_capState, &g_capWhy, "the cash cap read");
        return util::notify("Reading the cash cap faulted: it stays at $20,000 until you restart");
    }
    if (now == kRaisedCap) {
        g_capAt = at;
        return;
    }
    if (now != kStockCap) {
        if (!g_capSaid) util::log("more_mapmoney: the cash slot holds %lld, not 20000: cap left alone", static_cast<long long>(now));
        g_capSaid = true;
        return;
    }
    if ((at & 7) || !writableMem(at, 8)) {
        if (!g_capSaid) util::log("more_mapmoney: the cash slot's entry isn't aligned or writable: cap left alone");
        g_capSaid = true;
        return;
    }
    const int r = swap64(at, kStockCap, kRaisedCap);
    if (r < 0) {
        g_capLift = false;
        capRestore();
        fault(&g_capState, &g_capWhy, "the cap write");
        return util::notify("Writing the cash cap faulted: it stays at $20,000 until you restart");
    }
    if (r > 0) {
        g_capAt = at;
        util::log("more_mapmoney: cash cap lifted at %016llX", static_cast<unsigned long long>(at));
    }
}

void capChanged() {
    if (g_capLift) {
        if (!capOk()) {
            g_capLift = false;
            return util::notify("Not available: %s", g_capWhy.c_str());
        }
        g_capSaid = false;
        g_capNext = 0;
        capTick();
        if (g_capAt) util::notify("Cash cap lifted: the game's own pickups and payments can take you past $20,000");
        else if (g_capLift) util::notify("The cash cap couldn't be found yet: it's tried again every second");
    } else {
        const bool had = g_capAt != 0;
        if (capRestore()) util::notify(had ? "Cash cap back to $20,000" : "Cash cap left at $20,000");
        else util::notify("The cash cap couldn't be put back (the game changed it): restart the game to be sure it's $20,000");
        int64_t cash = 0;  // more than the cap on hand: say what can happen to it now
        if (had && wallet::read(&cash) == wallet::Result::Ok && cash > kStockCap)
            util::notify("You have $%lld on hand, above the $20,000 cap: the game may cut it back at its next change",
                         static_cast<long long>(cash));
    }
}

}  // namespace

void waypointRows(ui::Menu& m) {
    if (g_savedMenu < 0) {
        g_savedMenu = ui::create("Waypoint on Saved Location");
        ui::get(g_savedMenu).remember = false;
        ui::get(g_savedMenu).rebuild = [](ui::Menu& p) {
            const std::vector<locations::Place> marks = bookmarks::list();
            if (marks.empty()) p.info("No saved locations yet", "Save one in Teleport > Saved Locations first.");
            const Vector3 here = game::coords(game::mover());
            for (const locations::Place& mk : marks) {
                const Vector3 pos = mk.pos;
                const std::string name = mk.name;
                const float d = std::hypot(pos.x - here.x, pos.y - here.y);
                p.action(name, util::fmt("Puts the waypoint on %s (%.1f, %.1f).", name.c_str(), pos.x, pos.y),
                         [pos, name] { setWaypoint(pos.x, pos.y, pos.z, name); })
                    .val([d] { return d < 1000.f ? util::fmt("%.0f m", d) : util::fmt("%.1f km", d / 1000.f); });
            }
        };
    }
    // Waypoint Manager: GotTwoApples by TideOPL, src/hook.rs (apply_set_new_waypoint, apply_clear_waypoint).
    m.list("Set Waypoint Ahead", &g_ahead, {"250 m", "500 m", "1 km", "2 km", "5 km"}, "Press to put a GPS waypoint that far "
           "ahead of you, with the game's own route to it (pick the distance with Left / Right). Game build 1.0.2.1 only.")
        .onEnter([] { setAhead(); }).exp()
        .action("Set Waypoint at Coordinates...", "Type X Y (spaces or commas) and the waypoint goes there, with the game's own "
                "route to it.", [] {
            ui::textInput("Waypoint X Y:", "", [](const std::string& s) {
                float x = 0, y = 0;
                if (!parseXY(s, &x, &y)) return util::notify("Type two numbers on the map, e.g. 120.5 -340");
                setWaypoint(x, y, 0.f, util::fmt("%.0f, %.0f", x, y));
            });
        }).exp()
        .action("Set Waypoint at Place...", "Type part of a place's name (Locations) and the waypoint goes to the nearest one "
                "that matches.", [] {
            ui::textInput("Place name:", "", [](const std::string& s) {
                const std::string q = util::trim(s);
                if (q.empty()) return;
                const std::vector<locations::Place> hit = locations::find(q, game::coords(game::mover()), 1);
                if (hit.empty()) return util::notify("No place matches \"%s\"", q.c_str());
                setWaypoint(hit[0].pos.x, hit[0].pos.y, hit[0].pos.z, hit[0].name);
            });
        }).exp()
        .link("Set Waypoint on Saved Location", g_savedMenu, "Puts the waypoint on one of your saved locations.").exp()
        .action("Clear Waypoint", "Takes the waypoint (and its route) off the map.", [] { clearWaypoint(); }).exp()
        // Teleport to nearest blip: GotTwoApples by TideOPL, src/trainer.rs (find_nearest_poi_blip).
        .action("Teleport to Nearest Map Blip", "Takes you (and your car) to the nearest blip on the map, 25 m to 15 km away "
                "(shops, activities, contacts), on the ground. Reads the game's blip list; game build 1.0.2.1 only. Undo Last "
                "Teleport comes back.", [] { toNearestBlip(); }).exp();
}

void cashRows(ui::Menu& m) {
    // Cash cap: worldsmith by worldsmithh, core/src/wallet.rs (the slot-table offsets found in the game's code, above).
    m.toggle("Lift the $20,000 Cash Cap", &g_capLift, "Lets cash on hand go past the game's $20,000 limit: the game's own "
             "pickups, rewards and payments, and Kerosene's Add Cash and Set Cash, can then take you higher. Off, Turn "
             "Everything Off and Unload put the limit back to $20,000. Not yet confirmed in game, and untested: what loading a save made "
             "with more than $20,000 does (the game may cut it back, or worse): make a backup save first. Game build 1.0.2.1 "
             "only.", [] { capChanged(); }).exp().noSave();
}

void rows(ui::Menu& m) {
    waypointRows(m);
    cashRows(m);
}

bool cashCapLifted() { return g_capLift && g_capAt != 0; }

void tick(double now) {
    if (!g_capLift) {
        if (g_capAt) capRestore();
        return;
    }
    if (now < g_capNext) return;
    g_capNext = now + 1.0;
    capTick();
}

void reset() {
    g_capLift = false;
    capRestore();
}

namespace {
// DLL detach (ViceHook's Insert reload, or the game closing): without this the raised cap outlives Kerosene.asi, and the
// reloaded copy shows the option off while the game still has no $20,000 limit. The destructor runs from the CRT's
// DLL_PROCESS_DETACH, after DllMain: no natives, no ViceHook calls, no log; only the guarded read and compare-and-swap of
// the one entry this copy raised (the same checks as capRestore, without its notification and log).
struct DetachGuard {
    DetachGuard() {}
    ~DetachGuard() {
        const uintptr_t at = g_capAt;
        g_capAt = 0;
        g_capLift = false;
        uint32_t hash = 0;
        if (at && peek(at + kSlotEntryHash, &hash, 4) && hash == kCashSlot) swap64(at, kRaisedCap, kStockCap);
    }
};
DetachGuard g_detachGuard;
}  // namespace

}  // namespace more_mapmoney
