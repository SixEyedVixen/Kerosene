// Kerosene - Heat (Player > Wanted Level > Heat): Clear Heat, Clear Identification, and the icon switches.
//
// 0.11.0, from Gamen0ut's pull request #62 (the research and the record layout are his: research/heat/NOTES.md).
//
// After the stars are gone, GTA VI's police keep searching where the crime happened: the red "heat" stars under the
// minimap, which step down (3, 2, 1) until the game says "Heat cleared", and the profiling icons under them: what the
// police know about you (clothing, appearance, vehicle, weapon). No native ends it: the natives the scripts use for
// crimes and incidents didn't touch it, and none of them is called when the game clears it (traced in game). The heat
// lives in police records in the game's memory (16-byte aligned):
//
//   record +0x00   1, then a small count (1 / 1 in most heats, 2 / 1 in a heat set from 6 stars)
//   record +0x10   appearance: hair, face, hat, glasses (item hashes, to +0x2F)
//   record +0x30   clothing: shirt, trousers (to +0x3B); +0x3C the weapon group: erasing it didn't take the weapon icon
//                  away (a live check: a weapon in your hands in the area)
//   record +0x70   the vehicle model the police saw, and a hash after it (empty on foot)
//   record +0xC0   a count, then a second one up to it: 6 / 1 and 6 / 5 while the stars are still on, 6 / 6,
//                  7 / 7, 9 / 9 once only the heat is left (#113)
//   record +0x124  its top byte (+0x127): 1 while the partner (couple) icon showed, 0 once it went, in all 8 records of
//                  one heat (two Heat Snapshots, 2026-12-11). Partner Icon clears it (works in game, 2026-12-12)
//   record +0xD0   the heat tier, one of six hashes (1 DCE6E966 ... 6 9326A70C, the criminal-status tiers worldsmith by
//                  worldsmithh lists), and 0x6B1418B5 after it
//
// Checked in game on 1.0.2.1 (larp, 2026-12-10, #62): the tier set to 0 in every record -> "Heat cleared" at once; each
// part of the description set to 0 -> its icon goes while the heat goes on, and comes back when the values are written
// back (clothing, appearance, vehicle). Setting the tier one up or down didn't move the red stars on the HUD (left out).
//
// The records have no fixed address, so the first option looks for them (heat_scan.h): writable private memory below
// 8 GB (where every record seen was). The records found are kept while they still hold a heat tier, so the switches
// after the first one act at once, with no search. A record is only taken when the head, the count, the tier and its
// tag match; it is checked again before every write, and each write is a compare-and-swap of the value read (under
// SEH), so memory the game has since reused is never written. Game build 1.0.2.1 only.
//
// 0.14.2 (#368, Vektor010's log): the search took 47-87 s for 5.1-5.5 GB, 4 ms a frame on the jobs fiber, and every
// spawn, loadout and wardrobe change waited behind it ("Still working on the last request"). Now:
//   - it runs on a thread of its own (below normal priority, no natives, it only reads), and nothing queues behind it.
//     It hands the records it finds to the UI fiber (tick, every frame), which checks them again and does every write,
//     as before, on the script thread.
//   - it reads only the memory in the game's working set (heatscan::Pages::Resident): the police records are memory the
//     game uses. The rest (paged out, or never touched: reading those makes Windows give them RAM, which grew the game
//     by gigabytes) is left out; the log says how much.
//   - the regions the last records were in are searched first, so the next heat's records turn up at once.
//   - a request while a search runs joins it (one more search after it) instead of "still looking".
// Clear Wanted Level (player.cpp) asks for the heat with clearAsync and goes on: it doesn't wait for the search either.
//
// ViceHook 0.29.0 has the heat as game fields (police.heat_tier, police.known_look.appearance / .clothing / .vehicle:
// its heatfields.cpp walks the game's own table, no memory scan). When they're there they are used instead of the
// search, and the search below stays as the fallback for an older ViceHook, another game build, or a field call that
// fails (fieldPass). The fields need the script thread (they call the game's lookups): every caller here is on the UI
// fiber, which is a script fiber. heat_tier takes 0 only (the game's own clear), a look takes 0 (hidden, kept) or 1.
#include "kerosene.h"
#include "heat_scan.h"

#include <algorithm>
#include <atomic>
#include <cmath>
#include <cstdio>
#include <cstring>
#include <functional>
#include <memory>
#include <mutex>
#include <string>
#include <vector>

namespace heat {
namespace {
using heatscan::isRecord;
using heatscan::kRecordSize;
using heatscan::kTierOff;
using heatscan::peek;
using heatscan::swap32;
using heatscan::tierOf;
constexpr size_t kFaceFrom = 0x10, kFaceTo = 0x30;      // hair, face, hat, glasses: the appearance icon
constexpr size_t kOutfitFrom = 0x30, kOutfitTo = 0x3C;  // shirt, trousers: the clothing icon
constexpr size_t kCarFrom = 0x70, kCarTo = 0x78;        // the vehicle model the police saw, and a hash after it
constexpr size_t kPartnerOff = 0x124;                   // dword; its top byte (+0x127) is the partner (couple) flag
constexpr uint32_t kPartnerMask = 0xFF000000u;
constexpr int kMaxRecords = 32;
constexpr size_t kMaxHot = 8;                           // regions remembered to search first
constexpr double kRetry = 1.5;                          // Clear Wanted: none found as the stars went, looked for again

int level(uintptr_t r) {
    uint32_t t = 0;
    return isRecord(r, &t) ? tierOf(t) : 0;
}

// ---- the game's own list of heat records ---------------------------------------------------------------------------
// The records themselves, for the partner flag and Heat Snapshot (ViceHook's fields have the tier and the three looks, not
// these). Reached as ViceHook's heat fields do (src/heatfields.cpp, MIT): 0x00C7FF90(entity id) gives the player's heat
// component; its +0x58 is a table by entity handle, under it one by key, under that a list of record pointers. A record is
// tagged 6B1418B5 while it's live. The routine is checked by its first bytes, everything else is guarded reads.
struct Listed {
    uintptr_t at;
    uint32_t handle, key, tier, tag;
    bool live, mine;
};
uintptr_t playerPed();                                               // below, with CCTV
uintptr_t gameFn(uintptr_t rva, const uint8_t* sig, size_t n);       // below
#if defined(_WIN32) && defined(_MSC_VER)
constexpr uintptr_t kHeatCompRva = 0x00C7FF90;
constexpr size_t kEntityIdOff = 0x9C, kGroupSize = 0x110;
const uint8_t kHeatCompSig[8] = {0xB8, 0x11, 0x05, 0x00, 0x00, 0x48, 0x8D, 0x15};
uintptr_t callComponent(uintptr_t fn, uint32_t id) {
    __try {
        return reinterpret_cast<uintptr_t (*)(uint32_t)>(fn)(id);
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        return 0;
    }
}
template <class T> T at(uintptr_t p) {
    T v{};
    if (!p || !peek(p, &v, sizeof v)) v = T{};
    return v;
}
// Every used slot of one table (count, groups pointer): fn(key, value pointer).
template <class F> void eachSlot(uint32_t count, uintptr_t groups, F fn) {
    for (uint32_t g = 0; groups && g < count && g < 32; ++g) {
        const uintptr_t grp = groups + g * kGroupSize;
        uint8_t ctl[16];
        if (!peek(grp, ctl, sizeof ctl)) return;
        for (int i = 0; i < 16; ++i)
            if (ctl[i] != 0x80) fn(at<uint32_t>(grp + 0x10 + i * 16), at<uintptr_t>(grp + 0x18 + i * 16));
    }
}
uintptr_t heatComponent(uintptr_t ped) {
    const uintptr_t fn = ped ? gameFn(kHeatCompRva, kHeatCompSig, sizeof kHeatCompSig) : 0;
    const uint32_t id = fn ? at<uint32_t>(ped + kEntityIdOff) : 0;
    return id ? callComponent(fn, id) : 0;
}
// False: the list can't be reached (another build, no player): the memory search is used instead.
bool gameList(std::vector<Listed>* out) {
    const uintptr_t ped = playerPed(), comp = heatComponent(ped);
    if (!comp) return false;
    const uint32_t slot = at<uint32_t>(ped + kEntityIdOff) & 0x1FFFF;
    eachSlot(at<uint32_t>(comp + 0x58), at<uintptr_t>(comp + 0x60), [&](uint32_t handle, uintptr_t inner) {
        if (!inner) return;
        eachSlot(at<uint32_t>(inner), at<uintptr_t>(inner + 8), [&](uint32_t key, uintptr_t recs) {
            const uint32_t n = recs ? at<uint32_t>(recs + 4) : 0;
            const uintptr_t arr = recs ? at<uintptr_t>(recs + 8) : 0;
            for (uint32_t k = 0; arr && k < n && k < 8 && out->size() < size_t(kMaxRecords); ++k) {
                const uintptr_t r = at<uintptr_t>(arr + k * 8);
                if (!r) continue;
                const uint32_t tag = at<uint32_t>(r + kTierOff + 4);
                out->push_back({r, handle, key, at<uint32_t>(r + kTierOff), tag, tag == heatscan::kTierTag && at<uint32_t>(r + 4) == 1,
                                (handle & 0x1FFFF) == slot});
            }
        });
    });
    return true;
}
#else
bool gameList(std::vector<Listed>*) { return false; }  // the simulator: its test memory is searched
#endif

// ---- the search thread ---------------------------------------------------------------------------------------------
// Order: what one search goes through. Out: what it found, under g_mx (the thread adds, the UI fiber takes).
struct Order {
    int gen = 0;
    std::vector<heatscan::Range> hot;   // searched first
#if defined(_WIN32) && defined(_MSC_VER)
    HMODULE self = nullptr;             // the thread's own reference to Kerosene (FreeLibraryAndExitThread)
#endif
};
struct Out {
    int gen = 0;
    std::vector<uintptr_t> found;       // records not taken by the UI fiber yet
    bool done = false;
    heatscan::Stats mem;
    double secs = 0;
    int records = 0;
    bool viaFields = false;             // answered by fieldPass, not a search
};
std::mutex g_mx;
Out g_out;
std::atomic<bool> g_stop{false};        // Kerosene unloading: a search ends at its next chunk

// A plugin reload's new copy runs the game now: this one's search stops (its thread holds this copy loaded).
bool stopping() {
    if (!g_stop && instance::otherCopyOwns()) g_stop = true;
    return g_stop;
}

void searchMain(const Order& o) {
    const double t0 = util::now();
    uintptr_t seen[kMaxRecords];
    int n = 0;
    auto on = [&](uintptr_t r, uint32_t) {
        for (int i = 0; i < n; ++i) if (seen[i] == r) return true;
        seen[n++] = r;
        {
            std::lock_guard<std::mutex> lk(g_mx);
            if (g_out.gen == o.gen) g_out.found.push_back(r);
        }
        return n < kMaxRecords;
    };
    heatscan::Stats mem;
    bool go = !stopping();
    for (const heatscan::Range& h : o.hot)  // where the last records were
        if (go) go = heatscan::search(h.from, h.to, heatscan::Pages::Resident, nullptr, 0, g_stop, mem, on) && !stopping();
    if (go) heatscan::search(heatscan::kScanFrom, heatscan::kScanTo, heatscan::Pages::Resident, o.hot.data(), o.hot.size(), g_stop, mem, on);
    std::lock_guard<std::mutex> lk(g_mx);
    if (g_out.gen != o.gen) return;
    g_out.mem = mem;
    g_out.secs = util::now() - t0;
    g_out.records = n;
    g_out.done = true;
}

#if defined(_WIN32) && defined(_MSC_VER)
DWORD WINAPI threadMain(LPVOID p) {
    Order* o = static_cast<Order*>(p);
    const HMODULE self = o->self;
    SetThreadPriority(GetCurrentThread(), THREAD_PRIORITY_BELOW_NORMAL);  // the game's threads first
    searchMain(*o);
    delete o;
    FreeLibraryAndExitThread(self, 0);
    return 0;
}
// False: no thread (the search is over, with nothing).
bool launch(Order* o) {
    if (!GetModuleHandleExW(GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS, reinterpret_cast<LPCWSTR>(&threadMain), &o->self)) {
        delete o;
        return false;
    }
    HANDLE t = CreateThread(nullptr, 256 * 1024, threadMain, o, STACK_SIZE_PARAM_IS_A_RESERVATION, nullptr);
    if (!t) {
        FreeLibrary(o->self);
        delete o;
        return false;
    }
    CloseHandle(t);
    return true;
}
#else
bool launch(Order* o) {  // the simulator: the search runs at once, and the UI fiber takes its answer next frame
    searchMain(*o);
    delete o;
    return true;
}
#endif

void unloadNow() { g_stop = true; }  // ViceHook's unload handler: a search under way ends (its thread holds Kerosene)

// ---- the records found last, kept while they're still records with a heat tier ------------------------------------
// A part of the description hidden (an icon switched off) is saved per record, and written back when it's switched on.
struct Part {
    size_t from, to;
    uint32_t saved[8];
    bool hidden;
};
struct Rec {
    uintptr_t at;
    Part face{kFaceFrom, kFaceTo, {}, false}, outfit{kOutfitFrom, kOutfitTo, {}, false}, car{kCarFrom, kCarTo, {}, false};
};
std::vector<Rec> g_recs;
std::vector<heatscan::Range> g_hot;     // the regions records were found in, the latest first
bool g_outfitIcon = true, g_faceIcon = true, g_carIcon = true, g_partnerIcon = true;
double g_nextCheck = 0;

// The requests (UI fiber only).
bool g_searching = false;               // a search is out
int g_gen = 0;
bool g_again = false;                   // a request came while it ran: one more search after it
bool g_clearing = false;                // every record seen is cleared, until the requests are answered
int g_cleared = 0, g_top = 0;           // what the clearing did so far: records, highest heat level
int g_retries = 0;                      // searches left when none is found (Clear Wanted as the stars go)
double g_retryAt = 0;                   // when the next of them starts (0: none waiting)
bool g_iconsReq = false;                // the switches, applied when the search ends
bool g_fieldHeat = false;               // the last fieldPass found a heat (its records are ViceHook's: g_recs stays empty)
int g_fieldLeft = 0;                    // the tier the fields read when a clear went on to the search (0: it didn't)
bool g_heatUnseen = false;              // a field heat whose end no read has seen yet: a field call failed since (tick asks again)
struct Early { double at = 0; int count = 0, top = 0; } g_early;  // cleared by clearListed, for the clear that follows to report
std::vector<std::function<void(int, int, bool)>> g_waiting;  // clearAsync's callers

bool busy() { return g_searching || g_retryAt > 0 || g_clearing; }

// Drops the records that are gone or cleared. When the heat has ended (records known, none left) and it isn't the
// player's own switch being applied, the icons are the game's again: every switch back on, for the next heat.
void forgetGone(bool heatEnded = true) {
    if (g_recs.empty()) return;
    g_recs.erase(std::remove_if(g_recs.begin(), g_recs.end(), [](const Rec& r) { return level(r.at) == 0; }), g_recs.end());
    if (g_recs.empty() && heatEnded) g_outfitIcon = g_faceIcon = g_carIcon = g_partnerIcon = true;
}

void hide(uintptr_t r, Part& p) {
    if (p.hidden) return;
    uint32_t cur[8] = {};
    const size_t n = (p.to - p.from) / 4;
    if (!peek(r + p.from, cur, n * 4)) return;
    for (size_t k = 0; k < n; ++k) p.saved[k] = cur[k] && swap32(r + p.from + 4 * k, cur[k], 0) ? cur[k] : 0;
    p.hidden = true;
}

void show(uintptr_t r, Part& p) {
    if (!p.hidden) return;
    for (size_t k = 0; k < (p.to - p.from) / 4; ++k)
        if (p.saved[k]) swap32(r + p.from + 4 * k, 0, p.saved[k]);  // only where it's still erased
    p.hidden = false;
}

// Makes every known record match the switches. Each record is checked again first: one whose heat ended is dropped,
// never written (the game may have reused its memory).
void applyIcons() {
    forgetGone(false);
    for (Rec& r : g_recs) {
        if (!isRecord(r.at)) continue;
        if (g_faceIcon) show(r.at, r.face); else hide(r.at, r.face);
        if (g_outfitIcon) show(r.at, r.outfit); else hide(r.at, r.outfit);
        if (g_carIcon) show(r.at, r.car); else hide(r.at, r.car);
    }
}

// The partner flag, in every live record the game lists (else in those the search found): only its byte is cleared and
// given back, the rest of the dword is left as the game has it. A record no longer in the list is forgotten, never written.
struct PartnerKept { uintptr_t at; uint32_t was; };
std::vector<PartnerKept> g_partnerKept;
void applyPartner() {
    std::vector<uintptr_t> recs;
    std::vector<Listed> l;
    if (gameList(&l)) {
        for (const Listed& e : l) if (e.live) recs.push_back(e.at);
    } else {
        for (const Rec& r : g_recs) if (isRecord(r.at)) recs.push_back(r.at);
    }
    std::vector<PartnerKept> kept;
    for (uintptr_t r : recs) {
        uint32_t cur = 0, was = 0;
        for (const PartnerKept& k : g_partnerKept) if (k.at == r) was = k.was;
        if (!peek(r + kPartnerOff, &cur, 4)) continue;
        if (!g_partnerIcon) {
            if ((cur & kPartnerMask) && swap32(r + kPartnerOff, cur, cur & ~kPartnerMask)) was = cur & kPartnerMask;
            if (was) kept.push_back({r, was});
        } else if (was && !(cur & kPartnerMask)) {
            swap32(r + kPartnerOff, cur, cur | was);
        }
    }
    g_partnerKept.swap(kept);
}

const char* onOff(bool on) { return on ? "on" : "off"; }
void notifyIcons() {
    const int n = g_recs.empty() ? 1 : int(g_recs.size());  // the fields give no count of records: one heat
    util::notify(n == 1 ? "Clothing icon %s, appearance icon %s, vehicle icon %s (%d police record)"
                        : "Clothing icon %s, appearance icon %s, vehicle icon %s (%d police records)",
                 i18n::tr(onOff(g_outfitIcon)).c_str(), i18n::tr(onOff(g_faceIcon)).c_str(), i18n::tr(onOff(g_carIcon)).c_str(), n);
}

bool supported(bool quiet = false) {
    if (getGameVersion() == KEROSENE_GAME_BUILD) return true;
    if (!quiet) util::notify("Heat: needs game build 1.0.2.1");
    return false;
}

// A record's heat level to 0 (checked again first; a compare-and-swap of the tier read).
void clear(uintptr_t r) {
    uint32_t tier = 0;
    if (isRecord(r, &tier) && swap32(r + kTierOff, tier, 0)) {
        ++g_cleared;
        g_top = std::max(g_top, tierOf(tier));
    }
}

void rememberRegion(uintptr_t r) {
    heatscan::Range rg{};
    if (!heatscan::regionOf(r, &rg)) return;
    g_hot.erase(std::remove_if(g_hot.begin(), g_hot.end(), [&](const heatscan::Range& h) { return h.from < rg.to && rg.from < h.to; }),
                g_hot.end());
    g_hot.insert(g_hot.begin(), rg);
    if (g_hot.size() > kMaxHot) g_hot.resize(kMaxHot);
}

// A record the search found: checked again, kept, and cleared if a clear is asked for.
void take(uintptr_t r) {
    if (!isRecord(r)) return;
    if (g_recs.size() < size_t(kMaxRecords) && std::none_of(g_recs.begin(), g_recs.end(), [r](const Rec& k) { return k.at == r; })) {
        g_recs.push_back(Rec{r});
        rememberRegion(r);
    }
    if (g_clearing) clear(r);  // kept or not
}

// ---- ViceHook 0.29.0's game fields: the heat without a memory search ------------------------------------------------
constexpr const char* kTierField = "police.heat_tier";
constexpr const char* kLookField[3] = {"police.known_look.appearance", "police.known_look.clothing", "police.known_look.vehicle"};

// Looked up with GetProcAddress, as the other calls newer than this SDK's oldest ViceHook are (input.cpp, hud.cpp):
// a ViceHook without them leaves the pointers null and every request goes to the memory search.
struct FieldFns {
    int (*info)(const char*, char*, int) = nullptr;
    BOOL (*get)(Entity, const char*, double*) = nullptr;
    BOOL (*set)(Entity, const char*, double) = nullptr;
};
const FieldFns& fieldFns() {
    static const FieldFns f = [] {
        FieldFns r;
        if (HMODULE vh = GetModuleHandleW(L"ViceHook.dll")) {
            r.info = reinterpret_cast<decltype(r.info)>(reinterpret_cast<void*>(GetProcAddress(vh, "gameFieldInfo")));
            r.get = reinterpret_cast<decltype(r.get)>(reinterpret_cast<void*>(GetProcAddress(vh, "gameFieldGet")));
            r.set = reinterpret_cast<decltype(r.set)>(reinterpret_cast<void*>(GetProcAddress(vh, "gameFieldSet")));
        }
        if (!r.info || !r.get || !r.set) r = FieldFns{};
        return r;
    }();
    return f;
}
bool fieldGet(const char* name, double* v) { return fieldFns().get && fieldFns().get(Entity{}, name, v); }
bool fieldSet(const char* name, double v) { return fieldFns().set && fieldFns().set(Entity{}, name, v); }

// "" when the fields can be used; else why not (gameFieldInfo: -1 an older ViceHook, 0 this game build's code differs).
std::string fieldsWhy() {
    if (!fieldFns().info) return "this ViceHook has no game fields";
    char what[200] = "";
    return fieldFns().info(kTierField, what, sizeof what) == 1 ? std::string() : std::string(what[0] ? what : "gameFieldInfo gave nothing");
}

// The switches to the game: a look off is hidden (ViceHook keeps it), on is given back. False when a call fails: the
// writes before it stand, so the switches are then read back from the game and show what it has.
bool applyLooks() {
    bool* const sw[3] = {&g_faceIcon, &g_outfitIcon, &g_carIcon};
    for (int i = 0; i < 3; ++i)
        if (!fieldSet(kLookField[i], *sw[i] ? 1.0 : 0.0)) {
            util::log("heat: game field %s = %d failed", kLookField[i], *sw[i] ? 1 : 0);
            for (int j = 0; j < 3; ++j) {
                double v = 0;
                if (fieldGet(kLookField[j], &v)) *sw[j] = v != 0;
            }
            return false;
        }
    return true;
}

// One request through the fields, standing in for one search: the clear (tier 0, the game's own) when one is asked for,
// the heat noted for the switches; the answer is queued like a search's, so pump and finish go on as before. False:
// the fields can't be used or a call failed, and this request goes to the memory search (the log line says which path).
bool fieldPass() {
    const bool had = g_fieldHeat || g_heatUnseen;  // a field heat seen before: if it has ended since, the switches go back as tick does it
    g_fieldHeat = false;
    g_fieldLeft = 0;
    g_heatUnseen = had;  // kept through every "return false" below (the search can't see this heat end); dropped when the pass answers
    const std::string why = fieldsWhy();
    if (!why.empty()) {
        util::log("heat: path = memory search (ViceHook game fields not usable: %s)", why.c_str());
        return false;
    }
    double tier = 0;
    if (!fieldGet(kTierField, &tier)) {
        util::log("heat: path = memory search (gameFieldGet %s failed)", kTierField);
        return false;
    }
    if (had && tier == 0) g_outfitIcon = g_faceIcon = g_carIcon = g_partnerIcon = true;  // ended before tick's once-a-second check saw it
    bool cleared = false;
    if (g_clearing && tier > 0) {
        if (!fieldSet(kTierField, 0.0)) {
            util::log("heat: path = memory search (gameFieldSet %s = 0 failed)", kTierField);
            g_fieldLeft = int(tier);
            return false;
        }
        double left = 0;  // the set clears the player's record only: read back, so a clear that changed nothing isn't reported as one
        if (!fieldGet(kTierField, &left) || left > 0) {
            util::log("heat: path = memory search (game fields: tier %d after the game's own clear, was %d)", int(left), int(tier));
            g_fieldLeft = int(left > 0 ? left : tier);
            return false;
        }
        cleared = true;
        ++g_cleared;
        g_top = std::max(g_top, int(tier));
        g_outfitIcon = g_faceIcon = g_carIcon = g_partnerIcon = true;  // the heat is over: the icons are the game's again, as forgetGone does
    }
    g_fieldHeat = tier > 0 && !cleared;
    util::log("heat: path = ViceHook game fields: heat tier %d%s", int(tier), cleared ? " -> 0 (cleared by the game's own clear)" : g_clearing ? " (no heat to clear)" : "");
    std::lock_guard<std::mutex> lk(g_mx);
    g_out = Out{};
    g_out.gen = ++g_gen;
    g_out.done = g_out.viaFields = true;
    g_heatUnseen = false;
    g_searching = true;  // pump answers it next frame
    return true;
}

void startSearch() {
    if (g_stop) return;
    if (fieldPass()) return;
    static const bool s_unloadHandler = util::onPluginUnload(&unloadNow);
    (void)s_unloadHandler;
    auto* o = new Order;
    o->hot = g_hot;
    {
        std::lock_guard<std::mutex> lk(g_mx);
        g_out = Out{};
        g_out.gen = o->gen = ++g_gen;
    }
    g_searching = true;
    if (!launch(o)) {
        util::log("heat: the search thread didn't start");
        std::lock_guard<std::mutex> lk(g_mx);
        g_out.done = true;
    }
}

// Every request answered: the clear's callers, then the switches.
void finish() {
    if (g_clearing) {
        forgetGone();
        util::log("heat: %d record(s) cleared (highest heat level %d)", g_cleared, g_top);
        double tier = 0;  // the game may take a moment to end the heat after the search's writes, so this is said in the log only
        if (g_cleared > 0 && !g_fieldHeat && fieldsWhy().empty() && fieldGet(kTierField, &tier) && tier > 0)
            util::log("heat: the search cleared its records and police.heat_tier still reads %d", int(tier));
        auto waiting = std::move(g_waiting);
        g_waiting.clear();
        const int cleared = g_cleared, top = g_top;
        g_clearing = false;
        g_cleared = g_top = 0;
        g_retries = 0;
        for (auto& f : waiting) f(cleared, top, true);
    }
    if (g_iconsReq) {
        g_iconsReq = false;
        forgetGone(false);
        const bool fields = g_fieldHeat || g_heatUnseen;  // a field heat, seen by this pass or by an earlier one: ViceHook has its hidden looks
        if (g_recs.empty() && !fields) {
            g_outfitIcon = g_faceIcon = g_carIcon = g_partnerIcon = true;
            util::notify("No heat: the icons only show while the police are searching");
        } else {
            const bool refused = fields && !applyLooks();  // the switches are the game's own after a refusal
            if (!g_recs.empty()) applyIcons();
            applyPartner();
            if (refused) util::notify("Heat: the game refused an icon change (see ViceHook.log)");
            else notifyIcons();
        }
    }
}

// UI fiber, every frame: the records the search found so far, and what follows when it ends.
void pump(double now) {
    if (!g_searching) {
        if (g_retryAt > 0 && now >= g_retryAt) {
            g_retryAt = 0;
            startSearch();
        }
        return;
    }
    std::vector<uintptr_t> got;
    Out end;
    bool done = false;
    {
        std::lock_guard<std::mutex> lk(g_mx);
        got.swap(g_out.found);
        done = g_out.done;
        if (done) end = g_out;
    }
    for (uintptr_t r : got) take(r);
    if (!done) return;
    g_searching = false;
    if (!end.viaFields)
        util::log("heat: path = memory search: searched %llu MB in memory in %.2f s (%llu MB not in memory left out): %d candidate(s), %d police record(s)",
                  (unsigned long long)(end.mem.searched >> 20), end.secs, (unsigned long long)(end.mem.left >> 20), end.mem.candidates,
                  end.records);
    if (g_stop) return;
    if (g_again) {  // a request came during it: its records may be where this one had already been
        g_again = false;
        startSearch();
        return;
    }
    if (g_clearing && g_cleared == 0 && g_retries > 0) {  // none yet: the heat may start a moment after the stars go
        --g_retries;
        g_retryAt = now + kRetry;
        const auto waiting = g_waiting;  // a copy: a caller may ask again from its callback
        for (auto& f : waiting) f(0, 0, false);
        return;
    }
    finish();
}

// The switches to the records: at once when they're known, otherwise after a search.
void icons() {
    if (!supported()) { g_outfitIcon = g_faceIcon = g_carIcon = g_partnerIcon = true; return; }
    if (busy()) { g_iconsReq = true; return; }  // applied when the search ends, as the switches are then
    forgetGone(false);
    // Not while a field heat is on: ViceHook may have a look it hid, which the records here can't give back.
    if (!g_recs.empty() && !g_fieldHeat && !g_heatUnseen) {
        applyIcons();
        applyPartner();
        notifyIcons();
        return;
    }
    g_iconsReq = true;
    startSearch();
}
}  // namespace

// Every record's heat level to 0: the known ones at once (the game ends the heat as soon as they're 0), then any others
// a search finds. done(cleared, top, final) on the UI fiber: final once every search is over; before that (final false)
// when a search found none and another follows (retries: Clear Wanted, whose heat may start as the stars go). cleared -1:
// not game build 1.0.2.1 (done is called at once). Clear Wanted Level (0.12.1, from Syarx's #85) asks for it after the
// stars; Clear Heat too.
void clearAsync(std::function<void(int, int, bool)> done, int retries) {
    if (getGameVersion() != KEROSENE_GAME_BUILD) {
        if (done) done(-1, 0, true);
        return;
    }
    if (g_early.count && util::now() - g_early.at < 10.0) {  // Clear Wanted Level cleared these as it was pressed
        g_cleared += g_early.count;
        g_top = std::max(g_top, g_early.top);
    }
    g_early = Early{};
    g_clearing = true;
    g_retries = std::max(g_retries, retries);
    for (const Rec& r : g_recs) clear(r.at);
    if (done) g_waiting.push_back(std::move(done));
    if (g_searching) {
        g_again = true;
    } else {
        g_retryAt = 0;
        startSearch();
    }
}

// The heat ended at once through ViceHook's field, before the crime it belongs to is wiped (Clear Wanted Level, Never
// Wanted). Nothing without the fields: the clear that follows does it all.
int clearListed() {
    double tier = 0, left = 0;
    if (getGameVersion() != KEROSENE_GAME_BUILD || !fieldsWhy().empty() || !fieldGet(kTierField, &tier) || tier <= 0) return 0;
    if (!fieldSet(kTierField, 0.0) || !fieldGet(kTierField, &left) || left > 0) return 0;
    g_early = Early{util::now(), 1, int(tier)};
    util::log("heat: heat tier %d cleared before the crime records", int(tier));
    return 1;
}

void clearHeat(bool quiet) {
    if (!supported(quiet)) return;
    clearAsync([quiet](int cleared, int top, bool final) {
        if (!final || quiet) return;
        double tier = 0;  // the game's own clear didn't end it and the search took over: say what the game reads now, not "cleared"
        if (g_fieldLeft > 0 && fieldGet(kTierField, &tier) && tier > 0) return util::notify("Heat: the game still reports heat level %d after the clear (see ViceHook.log)", int(tier));
        if (cleared > 0) util::notify(cleared == 1 ? "Heat cleared (%d police record, heat level %d)" : "Heat cleared (%d police records, heat level %d)", cleared, top);
        else util::notify("No heat to clear");
    }, 0);
}

void clearIdentification() {
    g_outfitIcon = g_faceIcon = g_carIcon = g_partnerIcon = false;
    clearCctv(true);  // the CCTV icon (Windows only, below)
    icons();
}

std::string levelText() {
    if (busy()) return "...";
    double tier = 0;
    if (fieldsWhy().empty() && fieldGet(kTierField, &tier)) return tier > 0 ? util::fmt("%d", int(tier)) : std::string("-");
    int h = 0;
    for (const Rec& r : g_recs) h = std::max(h, level(r.at));
    return h ? util::fmt("%d", h) : std::string("-");
}

bool* outfitIcon() { return &g_outfitIcon; }
bool* faceIcon() { return &g_faceIcon; }
bool* carIcon() { return &g_carIcon; }
bool* partnerIcon() { return &g_partnerIcon; }
void iconsChanged() { icons(); }

void tick(double now) {  // UI fiber: the search's answers every frame; once a second, drops the records the game has ended
    pump(now);
    if ((g_fieldHeat || g_heatUnseen) && now >= g_nextCheck && !busy()) {  // the fields' heat ended by itself: the icons are the game's again (forgetGone's job below)
        double tier = 0;
        if (fieldGet(kTierField, &tier) && tier == 0) {
            g_fieldHeat = g_heatUnseen = false;
            g_outfitIcon = g_faceIcon = g_carIcon = g_partnerIcon = true;
            if (!g_recs.empty()) applyIcons();  // records the search kept get the switches back too
        }
        if (g_recs.empty()) { g_nextCheck = now + 1.0; return; }  // else the search's records get their check below
    }
    if (now < g_nextCheck || busy() || g_recs.empty()) return;
    g_nextCheck = now + 1.0;
    forgetGone();
}

// ---- Heat Snapshot: research for the cloud CCTV and partner (couple) icons ------------------------------------------
// A CCTV icon has shown with no police record at all (snapshot 003-cctv, 2026-12-12); 009 / 010 found it (CCTV, below). A snapshot writes every police record found (the bytes around
// it, and the memory each pointer-like value in it points to) and the player's crime state (KillianG/gta6-mod-sdk's
// lookup 0x04F68B80, MIT, signature-checked; +0xCC8C..: what the heat zones know of you) to
// Kerosene\heat-snapshots\NNN-label.txt: one taken with an icon on screen and one without show which bytes drive it.
// Reads only (guarded). Game build 1.0.2.1 only.
#if defined(_WIN32) && defined(_MSC_VER)
namespace {
const char* const kSnapLabels[] = {"no-icon", "cctv", "cloud-cctv", "partner", "several", "other"};
int g_snapLabel = 0;
int g_snapCount = 0;
constexpr uintptr_t kCrimeStateRva = 0x04F68B80, kLocalPlayerRva = 0x0AB56E38, kPedHandleOff = 0x9C;
constexpr size_t kCrimeStateSize = 0xCD00;
const uint8_t kCrimeStateSig[12] = {0x89, 0xC8, 0x25, 0x00, 0x00, 0x3E, 0x00, 0x3D, 0x00, 0x00, 0x06, 0x00};

uintptr_t crimeState() {  // the player's crime state, 0 if it can't be had (no C++ objects: SEH)
    __try {
        const uintptr_t base = reinterpret_cast<uintptr_t>(getGameBase());
        if (!base || memcmp(reinterpret_cast<const void*>(base + kCrimeStateRva), kCrimeStateSig, sizeof kCrimeStateSig) != 0) return 0;
        const uintptr_t player = *reinterpret_cast<const uintptr_t*>(base + kLocalPlayerRva);
        if (!player) return 0;
        const uint32_t handle = *reinterpret_cast<const uint32_t*>(player + kPedHandleOff);
        return reinterpret_cast<uintptr_t (*)(uint32_t)>(base + kCrimeStateRva)(handle);
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        return 0;
    }
}

void hexRows(FILE* f, uintptr_t from, size_t n, uintptr_t mark) {
    uint8_t b[0x400];
    for (size_t done = 0; done < n; done += sizeof b) {
        const size_t len = std::min(sizeof b, n - done);
        const uintptr_t at = from + done;
        if (!peek(at, b, len)) { fprintf(f, "  (unreadable %016llX)\n", (unsigned long long)at); continue; }
        for (size_t row = 0; row < len; row += 16) {
            const long long rel = (long long)(at + row) - (long long)mark;
            fprintf(f, "  %016llX %c%04llX:", (unsigned long long)(at + row), rel < 0 ? '-' : '+', (unsigned long long)(rel < 0 ? -rel : rel));
            for (size_t k = 0; k < 16 && row + k + 4 <= len; k += 4) {
                uint32_t d;
                memcpy(&d, b + row + k, 4);
                fprintf(f, " %08X", d);
            }
            fputc('\n', f);
        }
    }
}

bool pointerLike(uint64_t v) { return v >= 0x10000 && v < 0x7FFFFFFF0000ull && (v & 7) == 0; }

// The security cameras active near you, for the snapshot: the CCTV icon stayed with no police record left and no camera
// flag set, until the place was left (013 / 014, 2026-12-22). Every "cctv" component adds itself to a list at
// 0x075A09E0 (room for 16, how many, then pointers to its +0x90) in 0x0244D3F0: +0x90 its position, +0xB0 how much it
// notices, +0xB4 that as a state 0..3 (0x0244D170). Reads only.
void writeCameras(FILE* f, const Vector3& me) {
    constexpr uintptr_t kAddRva = 0x0244D3F0, kListRva = 0x075A09E0;
    static const uint8_t kAddSig[24] = {0x56, 0x57, 0x48, 0x83, 0xEC, 0x38, 0x48, 0x89, 0xCE, 0x48, 0x8D, 0x0D, 0x68, 0x36, 0x15, 0x05, 0xE8, 0x3B, 0x77, 0xBB, 0xFD, 0xE8, 0x86, 0x00};
    if (!gameFn(kAddRva, kAddSig, sizeof kAddSig)) {
        fprintf(f, "\n== cameras: not found\n");
        return;
    }
    const uintptr_t list = reinterpret_cast<uintptr_t>(getGameBase()) + kListRva;
    const uint32_t n = std::min<uint32_t>(at<uint32_t>(list + 4), 16);
    int cams = 0;
    for (uint32_t i = 0; i < n; ++i) cams += at<uintptr_t>(list + 8 + i * 8) != 0;
    fprintf(f, "\n== cameras active: %d\n", cams);
    for (uint32_t i = 0; i < n; ++i) {
        const uintptr_t slot = at<uintptr_t>(list + 8 + i * 8);
        if (!slot) continue;
        const uintptr_t c = slot - 0x90;
        const float x = at<float>(c + 0x90), y = at<float>(c + 0x94), z = at<float>(c + 0x98);
        fprintf(f, "\n== camera %u at (%.1f, %.1f, %.1f), %.1f m away, notices %.3f, state %d\n", i, x, y, z,
                std::sqrt((x - me.x) * (x - me.x) + (y - me.y) * (y - me.y) + (z - me.z) * (z - me.z)), at<float>(c + 0xB0),
                at<int>(c + 0xB4));
        hexRows(f, c, 0xC0, c);
        const uintptr_t data = at<uintptr_t>(c + 0x48), owner = at<uintptr_t>(c + 0x40);
        fprintf(f, " its data\n");
        hexRows(f, data, 0x40, data);
        fprintf(f, " its object\n");
        hexRows(f, owner, 0x100, owner);
    }
}

void writeSnapshot(int label, const std::vector<uintptr_t>& recs) {  // worker fiber; recs: what the search found
    const int n = int(recs.size());
    const std::wstring dir = util::dataDir() + L"heat-snapshots";
    CreateDirectoryW(dir.c_str(), nullptr);
    for (int tries = 0; tries < 1000; ++tries) {  // the next number not used yet (earlier sessions' snapshots are kept)
        ++g_snapCount;
        bool taken = false;
        for (const char* l : kSnapLabels) {
            const std::wstring p = dir + L"\\" + util::toWide(util::fmt("%03d-%s.txt", g_snapCount, l));
            if (GetFileAttributesW(p.c_str()) != INVALID_FILE_ATTRIBUTES) { taken = true; break; }
        }
        if (!taken) break;
    }
    const std::string name = util::fmt("%03d-%s.txt", g_snapCount, kSnapLabels[label]);
    FILE* f = _wfopen((dir + L"\\" + util::toWide(name)).c_str(), L"w");
    if (!f) return util::notify("Heat Snapshot: couldn't write %s", name.c_str());
    SYSTEMTIME t;
    GetLocalTime(&t);
    const Ped me = game::me();
    const Ped other = PLAYER::VI_GET_SECONDARY_PLAYER_PED();
    float apart = -1.f;
    if (game::exists(other)) {
        const Vector3 a = ENTITY::GET_ENTITY_COORDS(me, FALSE), b = ENTITY::GET_ENTITY_COORDS(other, FALSE);
        apart = std::sqrt((a.x - b.x) * (a.x - b.x) + (a.y - b.y) * (a.y - b.y) + (a.z - b.z) * (a.z - b.z));
    }
    const std::string partner = apart < 0 ? std::string("not around") : util::fmt("%.1f m away", apart);
    fprintf(f, "Kerosene heat snapshot %s, %04d-%02d-%02d %02d:%02d:%02d\n", kSnapLabels[label], t.wYear, t.wMonth, t.wDay,
            t.wHour, t.wMinute, t.wSecond);
    fprintf(f, "wanted level %d, in a vehicle %s, partner %s\n", PLAYER::GET_PLAYER_WANTED_LEVEL(me),
            game::vehicle().a ? "yes" : "no", partner.c_str());
    fprintf(f, "police records with a heat tier: %d\n", n);
    for (int i = 0; i < n; ++i) {
        uint32_t tier = 0;
        if (!isRecord(recs[i], &tier)) { fprintf(f, "\n== record %d at %016llX: ended since\n", i, (unsigned long long)recs[i]); continue; }
        fprintf(f, "\n== record %d at %016llX, heat level %d\n", i, (unsigned long long)recs[i], tierOf(tier));
        hexRows(f, recs[i] - 0x40, 0x180, recs[i]);  // 0x40 before it (the allocator header), the record, and after it
        uint64_t q[kRecordSize / 8] = {};
        if (!peek(recs[i], q, sizeof q)) continue;
        for (size_t k = 0; k < kRecordSize / 8; ++k) {
            if (!pointerLike(q[k])) continue;
            fprintf(f, " -> record +%02zX points to %016llX\n", k * 8, (unsigned long long)q[k]);
            hexRows(f, uintptr_t(q[k]), 0x100, uintptr_t(q[k]));
        }
    }
    {
        const Vector3 here = ENTITY::GET_ENTITY_COORDS(me, FALSE);
        fprintf(f, "\nyou are at (%.1f, %.1f, %.1f)\n", here.x, here.y, here.z);
        writeCameras(f, here);
    }
    // The game's own list, every record in it: idle ones and other owners' too (the cloud and lingering CCTV icons may be there).
    std::vector<Listed> list;
    if (gameList(&list)) {
        const uintptr_t comp = heatComponent(playerPed());
        fprintf(f, "\n== heat component at %016llX, %d listed record(s)\n", (unsigned long long)comp, int(list.size()));
        hexRows(f, comp, 0x238, comp);
        for (const Listed& e : list) {
            fprintf(f, "\n== listed at %016llX, owner %08X%s, key %08X, tag %08X%s, heat level %d\n", (unsigned long long)e.at, e.handle,
                    e.mine ? " (you)" : "", e.key, e.tag, e.live ? " (live)" : "", tierOf(e.tier));
            hexRows(f, e.at - 0x40, 0x180, e.at);
        }
    } else {
        fprintf(f, "\n== heat component: not found\n");
    }
    const uintptr_t cs = crimeState();
    if (cs) {
        fprintf(f, "\n== crime state at %016llX (0x%zX bytes)\n", (unsigned long long)cs, kCrimeStateSize);
        hexRows(f, cs, kCrimeStateSize, cs);
    } else {
        fprintf(f, "\n== crime state: not found (not build 1.0.2.1, or no player)\n");
    }
    fclose(f);
    util::log("heat: snapshot %s, %d record(s), %d listed, camera %s, crime state %s", name.c_str(), n, int(list.size()),
              cctvText().c_str(), cs ? "saved" : "not found");
    util::notify("Heat Snapshot saved: Kerosene\\heat-snapshots\\%s (%d police record(s))", name.c_str(), n);
}
}  // namespace

void snapshot() {
    if (!supported()) return;
    const int label = std::max(0, std::min(g_snapLabel, int(sizeof kSnapLabels / sizeof *kSnapLabels) - 1));
    std::vector<Listed> l;
    std::vector<uintptr_t> recs;
    if (gameList(&l)) for (const Listed& e : l) if (e.live) recs.push_back(e.at);
    if (!jobs::post("Saving a heat snapshot", [label, recs] { writeSnapshot(label, recs); }))
        util::log("heat: snapshot not saved: the job wasn't taken");
}
int* snapshotLabel() { return &g_snapLabel; }

// ---- CCTV (EXP, from snapshots 009-cctv / 010-no-icon, 2026-12-12) ------------------------------------------------
// The CCTV icon isn't kept with the police records or in the crime state: the two snapshots differ only in the copy the
// HUD reads at crime state +0xCC8C, bit 0x04. The game's publish routine (0x03BB4E00, KillianG) fills that bit from
// 0x0095C500(ped): true while the ped's tracker in the police system's perception registry (lock 0x0751AD38) lists a
// watcher flagged 0x20 (a camera). The tracker is made once, with the ped's crime state; the game's own in-session clear
// (the crime-state clear at 0x05828C98) empties it with 0x01ABEA90(ped, 1): its watcher lists and maps emptied under the
// registry's lock, and every watcher told to forget the ped. Clear CCTV makes that same call, so a camera that sees you
// later records you again. (0x01CCD830 frees the tracker for good: only for a crime state that's being destroyed.)
// Build 1.0.2.1 only: both routines are signature-checked first, and the ped is checked against the player's handle
// before either is called (both take the registry's lock: a fault inside would leave it held). A fault switches CCTV
// off for the session. UI fiber.
namespace {
constexpr uintptr_t kCctvSeenRva = 0x0095C500, kCctvResetRva = 0x01ABEA90;
const uint8_t kCctvSeenSig[24] = {0x41, 0x57, 0x41, 0x56, 0x41, 0x54, 0x56, 0x57, 0x53, 0x48, 0x83, 0xEC,
                                  0x28, 0x8B, 0x05, 0x25, 0xE8, 0xBB, 0x06, 0x48, 0x89, 0xCE, 0x49, 0xBF};
const uint8_t kCctvResetSig[24] = {0x41, 0x57, 0x41, 0x56, 0x41, 0x55, 0x41, 0x54, 0x56, 0x57, 0x53, 0x48,
                                   0x83, 0xEC, 0x60, 0xC5, 0xF8, 0x57, 0xC0, 0x89, 0xD3, 0x48, 0x89, 0xCE};
bool g_cctvOff = false;  // a call faulted: not called again this session

uintptr_t gameFn(uintptr_t rva, const uint8_t* sig, size_t n) {  // 0 when the code there isn't the one expected
    __try {
        const uintptr_t base = reinterpret_cast<uintptr_t>(getGameBase());
        if (!base || memcmp(reinterpret_cast<const void*>(base + rva), sig, n) != 0) return 0;
        return base + rva;
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        return 0;
    }
}

// The player's ped: the crime state's +0x08 (low four bits are tags, KillianG), and only when that ped's own handle
// (+0x9C) is the player's: a stale or wrong pointer is never handed to a routine that holds the registry's lock.
uintptr_t pedOf(uintptr_t cs) {
    __try {
        const uintptr_t base = reinterpret_cast<uintptr_t>(getGameBase());
        const uintptr_t player = *reinterpret_cast<const uintptr_t*>(base + kLocalPlayerRva);
        if (!player) return 0;
        const uint32_t handle = *reinterpret_cast<const uint32_t*>(player + kPedHandleOff);
        const uintptr_t ped = *reinterpret_cast<const uintptr_t*>(cs + 8) & ~uintptr_t(0xF);
        if (ped < 0x10000 || *reinterpret_cast<const uint32_t*>(ped + kPedHandleOff) != handle) return 0;
        return ped;
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        return 0;
    }
}
uintptr_t playerPed() {
    const uintptr_t cs = crimeState();
    return cs ? pedOf(cs) : 0;
}

int callSeen(uintptr_t fn, uintptr_t ped) {
    __try {
        return reinterpret_cast<bool (*)(uintptr_t)>(fn)(ped) ? 1 : 0;
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        return -1;
    }
}

bool callReset(uintptr_t fn, uintptr_t ped) {
    __try {
        reinterpret_cast<void (*)(uintptr_t, bool)>(fn)(ped, true);
        return true;
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        return false;
    }
}

void cctvFault(const char* where) {
    g_cctvOff = true;
    util::log("heat: cctv: %s faulted: CCTV is off for this session", where);
}
}  // namespace

int cctvSeen() {
    if (g_cctvOff) return -1;
    const uintptr_t fn = gameFn(kCctvSeenRva, kCctvSeenSig, sizeof kCctvSeenSig);
    const uintptr_t ped = fn ? playerPed() : 0;
    if (!ped) return -1;
    const int s = callSeen(fn, ped);
    if (s < 0) cctvFault("the camera check");
    return s;
}

bool clearCctv(bool quiet) {
    const uintptr_t seen = g_cctvOff ? 0 : gameFn(kCctvSeenRva, kCctvSeenSig, sizeof kCctvSeenSig);
    const uintptr_t reset = seen ? gameFn(kCctvResetRva, kCctvResetSig, sizeof kCctvResetSig) : 0;
    const uintptr_t ped = reset ? playerPed() : 0;
    if (!ped) {
        if (!quiet) util::notify("CCTV: not available here (game build 1.0.2.1 only, or no player)");
        return false;
    }
    const int before = callSeen(seen, ped);
    if (before < 0) { cctvFault("the camera check"); return false; }
    if (!callReset(reset, ped)) {
        cctvFault("the clear");
        if (!quiet) util::notify("CCTV: couldn't be cleared");
        return false;
    }
    const int after = callSeen(seen, ped);
    if (after < 0) cctvFault("the camera check");
    util::log("heat: cctv cleared (seen before %d, after %d)", before, after);
    if (!quiet) {
        if (after == 1) util::notify("CCTV cleared, but a camera still sees you");
        else util::notify(before == 1 ? "CCTV cleared" : "No CCTV to clear");
    }
    return true;
}

std::string cctvText() {
    const int s = cctvSeen();
    return s < 0 ? std::string("?") : s ? std::string("Seen") : std::string("No");
}
#else
namespace { int g_snapLabel = 0; }
void snapshot() {}
int* snapshotLabel() { return &g_snapLabel; }
int cctvSeen() { return -1; }
bool clearCctv(bool) { return false; }
std::string cctvText() { return "?"; }
#endif

#if !(defined(_WIN32) && defined(_MSC_VER))
void setTestMemory(const void* p, size_t n) {  // simulator only: the memory the search goes through
    heatscan::testMemory().clear();
    if (p && n) heatscan::testMemory().push_back({reinterpret_cast<uintptr_t>(p), reinterpret_cast<uintptr_t>(p) + n});
}
#endif

}  // namespace heat
