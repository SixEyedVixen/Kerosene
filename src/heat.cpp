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
// The records have no fixed address, so the first option looks for them: writable private memory below 8 GB (where every
// record seen was), searched where it lies (no copy) on the worker fiber, about 4 ms of each frame. The records found are
// kept while they still hold a heat tier, so the switches after the first one act at once, with no search. A record is
// only taken when the head, the count, the tier and its tag match; it is checked again before every write, and each
// write is a compare-and-swap of the value read (under SEH), so memory the game has since reused is never written.
// Game build 1.0.2.1 only.
//
// Changes from #62: the search runs in place with an 8-byte stride and a time budget (it copied 32 MB a frame and
// checked every 4 bytes); a known record is checked again before each write (a heat that ended could leave a stale
// record whose memory the game reuses, and switching an icon back on wrote into it); a switch flipped during a search
// is applied when it ends (it was dropped with "already looking"); the switches act at once on known records (each one
// started a job); Clear Heat clears the known records at once, then searches for more; the page isn't remembered by
// Remember Options (a heat doesn't outlive the session); it builds in the simulator, which tests it.
#include "kerosene.h"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstring>
#include <string>
#include <vector>

namespace heat {
namespace {
constexpr uint32_t kTiers[6] = {0xDCE6E966u, 0xB846A9F9u, 0x79899614u, 0x622EEB4Eu, 0x5D81EFFBu, 0x9326A70Cu};
constexpr uint32_t kTierTag = 0x6B1418B5u;              // the dword after the tier
constexpr size_t kPairOff = 0xC0, kTierOff = 0xD0, kRecordSize = 0xD8;
constexpr size_t kFaceFrom = 0x10, kFaceTo = 0x30;      // hair, face, hat, glasses: the appearance icon
constexpr size_t kOutfitFrom = 0x30, kOutfitTo = 0x3C;  // shirt, trousers: the clothing icon
constexpr size_t kCarFrom = 0x70, kCarTo = 0x78;        // the vehicle model the police saw, and a hash after it
constexpr size_t kPartnerOff = 0x124;                   // dword; its top byte (+0x127) is the partner (couple) flag
constexpr uint32_t kPartnerMask = 0xFF000000u;
#if defined(_WIN32) && defined(_MSC_VER)
constexpr uintptr_t kScanFrom = 0x10000, kScanTo = 0x200000000ull;  // below 8 GB: where every record seen was
#else
constexpr uintptr_t kScanFrom = 0x10000, kScanTo = ~uintptr_t(0);    // simulator: its test memory, wherever it is
#endif
constexpr size_t kChunk = 0x10000;                      // searched in one guarded call
constexpr double kBudget = 0.004;                       // seconds of each frame the search may use
constexpr int kMaxRecords = 32, kMaxHits = 64;

bool isTier(uint32_t v) {
    for (uint32_t t : kTiers) if (t == v) return true;
    return false;
}
int tierOf(uint32_t v) {
    for (int i = 0; i < 6; ++i) if (kTiers[i] == v) return i + 1;
    return 0;
}

// ---- memory access: guarded in the game (no C++ objects in these functions: SEH rules), plain in the simulator ------
#if defined(_WIN32) && defined(_MSC_VER)
bool peek(uintptr_t src, void* dst, size_t n) {
    __try {
        memcpy(dst, reinterpret_cast<const void*>(src), n);
        return true;
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        return false;
    }
}
bool swap32(uintptr_t at, uint32_t want, uint32_t put) {  // writes put only if at still holds want (atomic)
    __try {
        return uint32_t(InterlockedCompareExchange(reinterpret_cast<volatile LONG*>(at), LONG(put), LONG(want))) == want;
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        return false;
    }
}
// Offsets (8-byte steps) in [p, p + len) where a heat tier is followed by its tag; -1 if the memory faulted.
int scanChunk(uintptr_t p, size_t len, uint32_t* hits, int maxHits) {
    int n = 0;
    __try {
        const uint32_t* d = reinterpret_cast<const uint32_t*>(p);
        for (size_t i = 0; i + 1 < len / 4 && n < maxHits; i += 2)
            if (d[i + 1] == kTierTag && isTier(d[i])) hits[n++] = uint32_t(i * 4);
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        return -1;
    }
    return n;
}
// The region holding at: its end, and whether it's writable private memory to search.
bool region(uintptr_t at, uintptr_t* end, bool* search) {
    MEMORY_BASIC_INFORMATION mi{};
    if (!VirtualQuery(reinterpret_cast<const void*>(at), &mi, sizeof mi)) return false;
    *end = reinterpret_cast<uintptr_t>(mi.BaseAddress) + mi.RegionSize;
    *search = mi.State == MEM_COMMIT && mi.Type == MEM_PRIVATE && (mi.Protect & (PAGE_READWRITE | PAGE_EXECUTE_READWRITE)) &&
              !(mi.Protect & (PAGE_GUARD | PAGE_NOACCESS));
    return *end > at;
}
#else
// Simulator: plain access, and only the memory a test hands in (setTestMemory) is searched.
std::vector<std::pair<uintptr_t, uintptr_t>> g_testMemory;
bool peek(uintptr_t src, void* dst, size_t n) { memcpy(dst, reinterpret_cast<const void*>(src), n); return true; }
bool swap32(uintptr_t at, uint32_t want, uint32_t put) {
    return __sync_bool_compare_and_swap(reinterpret_cast<volatile uint32_t*>(at), want, put);
}
int scanChunk(uintptr_t p, size_t len, uint32_t* hits, int maxHits) {
    int n = 0;
    const uint32_t* d = reinterpret_cast<const uint32_t*>(p);
    for (size_t i = 0; i + 1 < len / 4 && n < maxHits; i += 2)
        if (d[i + 1] == kTierTag && isTier(d[i])) hits[n++] = uint32_t(i * 4);
    return n;
}
bool region(uintptr_t at, uintptr_t* end, bool* search) {
    uintptr_t next = 0;
    for (auto& r : g_testMemory) {
        if (at >= r.first && at < r.second) { *end = r.second; *search = true; return true; }
        if (r.first > at && (!next || r.first < next)) next = r.first;
    }
    if (!next) return false;
    *end = next;
    *search = false;
    return true;
}
#endif

bool isRecord(uintptr_t r, uint32_t* tier = nullptr) {
    uint8_t b[kRecordSize];
    if (r < kScanFrom || !peek(r, b, sizeof b)) return false;
    uint32_t head[2], pair[2], t = 0, tag = 0;
    memcpy(head, b, 8);
    memcpy(pair, b + kPairOff, 8);
    memcpy(&t, b + kTierOff, 4);
    memcpy(&tag, b + kTierOff + 4, 4);
    if (head[1] != 1 || head[0] == 0 || head[0] > 255 || pair[1] == 0 || pair[1] > pair[0] || pair[0] > 255 ||
        tag != kTierTag || !isTier(t))
        return false;
    if (tier) *tier = t;
    return true;
}
int level(uintptr_t r) {
    uint32_t t = 0;
    return isRecord(r, &t) ? tierOf(t) : 0;
}

// The police records with a heat tier now, not in skip. Worker fiber: about kBudget of each frame.
int find(uintptr_t* out, int max) {
    const double t0 = util::now();
    double slice = t0;
    size_t searched = 0;
    int candidates = 0, n = 0;
    uint32_t hits[kMaxHits];
    uintptr_t at = kScanFrom, end = 0;
    bool search = false;
    while (at < kScanTo && n < max && region(at, &end, &search)) {
        for (uintptr_t p = search ? at : end; p < end && p < kScanTo && n < max; p += kChunk) {
            const size_t len = size_t(std::min<uintptr_t>(kChunk, end - p));
            const int h = scanChunk(p, len, hits, kMaxHits);
            searched += len;
            for (int k = 0; k < h && n < max; ++k) {
                ++candidates;
                if (p + hits[k] < kTierOff) continue;
                const uintptr_t r = p + hits[k] - kTierOff;
                if (isRecord(r) && std::find(out, out + n, r) == out + n) out[n++] = r;
            }
            if (util::now() - slice >= kBudget) {
                WAIT(0);
                slice = util::now();
            }
        }
        at = end;
    }
    util::log("heat: searched %zu MB in %.1f s: %d candidate(s), %d police record(s)", searched >> 20, util::now() - t0,
              candidates, n);
    return n;
}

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
    uint32_t partnerSaved = 0;  // the partner flag's byte as it was (only that byte is touched)
    bool partnerHidden = false;
};
std::vector<Rec> g_recs;
bool g_outfitIcon = true, g_faceIcon = true, g_carIcon = true, g_partnerIcon = true;
bool g_busy = false, g_iconsPending = false;
double g_nextCheck = 0;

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

// The partner flag: only its byte is cleared and given back; the rest of the dword is left as the game has it.
void hidePartner(Rec& r) {
    if (r.partnerHidden) return;
    uint32_t cur = 0;
    if (!peek(r.at + kPartnerOff, &cur, 4)) return;
    r.partnerSaved = (cur & kPartnerMask) && swap32(r.at + kPartnerOff, cur, cur & ~kPartnerMask) ? cur & kPartnerMask : 0;
    r.partnerHidden = true;
}
void showPartner(Rec& r) {
    if (!r.partnerHidden) return;
    uint32_t cur = 0;
    if (r.partnerSaved && peek(r.at + kPartnerOff, &cur, 4) && !(cur & kPartnerMask)) swap32(r.at + kPartnerOff, cur, cur | r.partnerSaved);
    r.partnerHidden = false;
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
        if (g_partnerIcon) showPartner(r); else hidePartner(r);
    }
}

const char* onOff(bool on) { return on ? "on" : "off"; }
void notifyIcons() {
    const int n = int(g_recs.size());
    util::notify(n == 1 ? "Clothing icon %s, appearance icon %s, vehicle icon %s (%d police record)"
                        : "Clothing icon %s, appearance icon %s, vehicle icon %s (%d police records)",
                 i18n::tr(onOff(g_outfitIcon)).c_str(), i18n::tr(onOff(g_faceIcon)).c_str(), i18n::tr(onOff(g_carIcon)).c_str(), n);
}

bool supported(bool quiet = false) {
    if (getGameVersion() == KEROSENE_GAME_BUILD) return true;
    if (!quiet) util::notify("Heat: needs game build 1.0.2.1");
    return false;
}

bool start(const char* label, std::function<void()> fn, bool quiet = false) {
    if (g_busy) { if (!quiet) util::notify("Heat: still looking for the police records, a moment"); return false; }
    g_busy = true;
    if (!jobs::post(label, [fn] {
            fn();
            g_busy = false;
            if (g_iconsPending) {  // a switch flipped during the search: applied now, to the records found
                g_iconsPending = false;
                applyIcons();
                if (!g_recs.empty()) notifyIcons();
            }
        })) {
        g_busy = false;
        return false;
    }
    return true;
}

// The switches to the records: at once when they're known, otherwise after a search.
void icons(const char* label) {
    if (!supported()) { g_outfitIcon = g_faceIcon = g_carIcon = g_partnerIcon = true; return; }
    if (g_busy) { g_iconsPending = true; return; }  // applied when the search ends
    forgetGone(false);
    if (!g_recs.empty()) {
        applyIcons();
        notifyIcons();
        return;
    }
    start(label, [] {
        uintptr_t found[kMaxRecords];
        const int n = find(found, kMaxRecords);
        for (int i = 0; i < n; ++i) g_recs.push_back(Rec{found[i]});
        if (g_recs.empty()) {
            g_outfitIcon = g_faceIcon = g_carIcon = g_partnerIcon = true;
            g_iconsPending = false;
            util::notify("No heat: the icons only show while the police are searching");
            return;
        }
        g_iconsPending = false;  // the switches as they are now, including any flipped during the search
        applyIcons();
        notifyIcons();
    });
}
}  // namespace

// Worker fiber: every record's heat level to 0, the known ones at once (the game ends the heat as soon as they're 0), then
// any others the search finds. How many were cleared; *top the highest heat level among them. -1: not game build 1.0.2.1.
// Clear Heat runs it as its own job; Clear Wanted Level (0.12.1, from Syarx's #85) runs it after the stars.
int clearNow(int* top) {
    *top = 0;
    if (getGameVersion() != KEROSENE_GAME_BUILD) return -1;
    const bool wasBusy = g_busy;  // the UI fiber leaves the records alone while it's set (tick)
    g_busy = true;
    int cleared = 0;
    auto clear = [&](uintptr_t r) {
        uint32_t tier = 0;
        if (isRecord(r, &tier) && swap32(r + kTierOff, tier, 0)) { ++cleared; *top = std::max(*top, tierOf(tier)); }
    };
    for (const Rec& r : g_recs) clear(r.at);
    uintptr_t found[kMaxRecords];
    const int n = find(found, kMaxRecords);
    for (int i = 0; i < n; ++i) clear(found[i]);
    forgetGone();
    g_busy = wasBusy;
    util::log("heat: %d record(s) cleared (highest heat level %d)", cleared, *top);
    return cleared;
}

void clearHeat(bool quiet) {
    if (!supported(quiet)) return;
    start("Clearing the heat", [quiet] {
        int top = 0;
        const int cleared = clearNow(&top);
        if (quiet) return;
        if (cleared) util::notify(cleared == 1 ? "Heat cleared (%d police record, heat level %d)" : "Heat cleared (%d police records, heat level %d)", cleared, top);
        else util::notify("No heat to clear");
    }, quiet);
}

void clearIdentification() {
    g_outfitIcon = g_faceIcon = g_carIcon = g_partnerIcon = false;
    clearCctv(true);  // the CCTV icon (Windows only, below)
    icons("Clearing your identification");
}

std::string levelText() {
    if (g_busy) return "...";
    int h = 0;
    for (const Rec& r : g_recs) h = std::max(h, level(r.at));
    return h ? util::fmt("%d", h) : std::string("-");
}

bool* outfitIcon() { return &g_outfitIcon; }
bool* faceIcon() { return &g_faceIcon; }
bool* carIcon() { return &g_carIcon; }
bool* partnerIcon() { return &g_partnerIcon; }
void iconsChanged() { icons("Looking for the police records"); }

void tick(double now) {  // UI fiber: once a second, drops the records the game has ended
    if (now < g_nextCheck || g_busy || g_recs.empty()) return;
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

void writeSnapshot(int label) {  // worker fiber
    uintptr_t recs[kMaxRecords];
    const int n = find(recs, kMaxRecords);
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
        isRecord(recs[i], &tier);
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
    const uintptr_t cs = crimeState();
    if (cs) {
        fprintf(f, "\n== crime state at %016llX (0x%zX bytes)\n", (unsigned long long)cs, kCrimeStateSize);
        hexRows(f, cs, kCrimeStateSize, cs);
    } else {
        fprintf(f, "\n== crime state: not found (not build 1.0.2.1, or no player)\n");
    }
    fclose(f);
    util::log("heat: snapshot %s, %d record(s), crime state %s", name.c_str(), n, cs ? "saved" : "not found");
    util::notify("Heat Snapshot saved: Kerosene\\heat-snapshots\\%s (%d police record(s))", name.c_str(), n);
}
}  // namespace

void snapshot() {
    if (!supported()) return;
    const int label = std::max(0, std::min(g_snapLabel, int(sizeof kSnapLabels / sizeof *kSnapLabels) - 1));
    start("Saving a heat snapshot", [label] { writeSnapshot(label); });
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
    g_testMemory.clear();
    if (p && n) g_testMemory.push_back({reinterpret_cast<uintptr_t>(p), reinterpret_cast<uintptr_t>(p) + n});
}
#endif

}  // namespace heat
