// Kerosene - Object Spawner (Spawner > Object Spawner): props and objects in front of you, by catalog, by model name or
// 0x key, or a copy of the object you aim at; attach the last one to you or your vehicle; delete the last one or all.
//
// The methods follow these mods, used as research; this C++ is Kerosene's own (see release/THIRD-PARTY.txt):
//   GotTwoApples by TideOPL (https://github.com/TideOPL/GotTwoApples, GPL-3.0-or-later): the Object Spooner
//     (src/hook.rs start_prop_spawn / finish_prop_spawn / apply_spooner_native_attach / _detach): spawn ahead of you,
//     attach with ATTACH_ENTITY_TO_ENTITY (child, parent, bone 0, offset, rotation, 0, 0, 0, 1, 2), detach (1, 1).
//   worldsmith by worldsmithh (https://github.com/worldsmithh/WorldSmithTrainerVI, GPL-3.0-or-later): core/src/props.rs
//     (a list of named props, spawn ahead, delete the last / all of yours) and its "copy the prop" idea.
//   menyoo-dx12 (CHANGELOG: object spawner and spooner rows) for the page's shape.
// Every row is marked experimental: none of it was confirmed in game by Kerosene yet.
//
// How an object is made (build 1.0.2.1 only), checked against the game's code on disk:
//  * VI_CREATE_OBJECT_ASYNC (0xB5D931480F975EE7): its handler at 0x04C129C0 reads 11 cells: the 64-bit model key
//    (+0x00), the position (+0x08, 16 bytes), BOOLs at +0x18 and +0x20, +0x28 unread, BOOLs at +0x30 and +0x38, a u32
//    at +0x40, the cancel token (+0x48) and the task type token (+0x50); it returns the task. The cell values are the
//    ones ViceHook's own spawnObject uses (0, 1, 0, 0, 0, 0, 0 cancel, token), and so is the task type it looks the token
//    up by (0x5A67CA801EB43EC7, the object task). Kerosene's spawn.cpp explains the rest of the sequence (shared with its
//    vehicle and ped creation): the script program through the game's TLS slot, its token for the type, the task pinned
//    with the engine's strong-handle helper (0x0381A110), status 5 at +0x12, error at +0x20, the entity at +0x28, then
//    released (0x0205D410). The handler and both helpers are compared byte for byte with the build before anything is
//    called; on any difference the spawner says it's unavailable. Every engine call and every read of the game's memory
//    is inside __try in a small helper; a fault switches the spawner off for the session.
//  * If no script program or token is found this way, ViceHook's own spawnObject is tried (its documented API).
//  * Everything else is natives: SET_ENTITY_VISIBLE / AS_MISSION_ENTITY / HEADING, FREEZE_ENTITY_POSITION,
//    PLACE_OBJECT_ON_GROUND_PROPERLY (handler 0x04C16080 reads the entity and two BOOLs), ATTACH_ENTITY_TO_ENTITY
//    (handler 0x03C05B90: child, parent, bone u32, offset, rotation, four BOOLs, u32: it calls 0x03C36900, the routine
//    GotTwoApples calls directly), DETACH_ENTITY (0x03C071E0: entity, two BOOLs), DELETE_ENTITY / DELETE_OBJECT.
// Creation waits for the game, so it runs on the worker fiber (jobs::post); the rows run on the UI fiber.
#include "kerosene.h"
#include "more_props.h"

#include <cmath>
#include <cstring>
#if defined(_WIN32) && defined(_MSC_VER)
#include <intrin.h>
#endif

namespace more_props {
namespace {

// ============================================================================================================
//  The game's object task (build 1.0.2.1)
// ============================================================================================================
constexpr uint32_t kBuild = 1794606036u;
constexpr uint64_t kCreateObjectAsync = 0xB5D931480F975EE7ull;  // VI_CREATE_OBJECT_ASYNC
constexpr uint64_t kObjectTask = 0x5A67CA801EB43EC7ull;         // the object task type (ViceHook's spawnObject)
constexpr uintptr_t kPinRva = 0x0381A110, kUnpinRva = 0x0205D410, kHandlerRva = 0x04C129C0;
constexpr int kMaxFrames = 300;

// The first bytes of the two helpers, and the create handler up to its call (every argument it reads).
const uint8_t kPinSig[24] = {0x41, 0x57, 0x41, 0x56, 0x41, 0x54, 0x56, 0x57, 0x53, 0x48, 0x83, 0xEC,
                             0x38, 0x48, 0x89, 0xD7, 0x8B, 0x05, 0x06, 0xEA, 0x5E, 0x03, 0x65, 0x48};
const uint8_t kUnpinSig[24] = {0x41, 0x57, 0x41, 0x56, 0x41, 0x54, 0x56, 0x57, 0x53, 0x48, 0x83, 0xEC,
                               0x28, 0x83, 0x39, 0x00, 0x48, 0x89, 0xCE, 0x0F, 0x84, 0xC4, 0x00, 0x00};
const uint8_t kHandlerSig[126] = {
    0x41, 0x56, 0x56, 0x57, 0x55, 0x53, 0x48, 0x83, 0xEC, 0x60, 0x83, 0x79, 0x10, 0x00, 0x48, 0x89, 0xCE, 0x0F, 0x88, 0x80, 0x00,
    0x00, 0x00, 0x48, 0x8D, 0x3D, 0x02, 0x1B, 0xEC, 0x05, 0x48, 0x89, 0xF9, 0xE8, 0x5A, 0x21, 0x3F, 0xFB, 0x48, 0x8B, 0x06, 0x48,
    0x8D, 0x54, 0x24, 0x50, 0xC5, 0xF8, 0x10, 0x40, 0x08, 0x83, 0x78, 0x20, 0x00, 0x8B, 0x68, 0x38, 0x44, 0x8B, 0x50, 0x50, 0x4C,
    0x8B, 0x58, 0x48, 0x8B, 0x58, 0x40, 0x44, 0x8B, 0x70, 0x30, 0x41, 0x0F, 0x95, 0xC1, 0x83, 0x78, 0x18, 0x00, 0xC5, 0xF8, 0x29,
    0x02, 0x48, 0x8B, 0x08, 0x44, 0x89, 0x54, 0x24, 0x40, 0x4C, 0x89, 0x5C, 0x24, 0x38, 0x89, 0x5C, 0x24, 0x30, 0x41, 0x0F, 0x95,
    0xC0, 0x85, 0xED, 0x0F, 0x95, 0x44, 0x24, 0x28, 0x45, 0x85, 0xF6, 0x0F, 0x95, 0x44, 0x24, 0x20, 0xE8, 0x32, 0xF6, 0x00, 0x00};

bool yes(BOOL r) { return (r & 0xFF) != 0; }  // a BOOL result: only its low byte is meaningful

bool g_off = false;     // a fault in the game's code or memory: the spawner is off for this session
int g_sigState = -1;    // -1 not checked yet, 0 the code differs, 1 it's the code expected
uintptr_t g_lo = 0, g_hi = 0;
int g_slot = -1;

void faulted(const char* where) {
    if (!g_off) util::log("props: %s faulted: the Object Spawner is off for this session", where);
    g_off = true;
}

bool readable(uint64_t p, size_t n) {
    if (p < 0x10000 || p + n < p) return false;
    MEMORY_BASIC_INFORMATION mi;
    for (uint64_t q = p & ~0xFFFull; q < p + n; q += 0x1000) {
        if (!VirtualQuery(reinterpret_cast<void*>(q), &mi, sizeof(mi)) || mi.State != MEM_COMMIT ||
            (mi.Protect & (PAGE_GUARD | PAGE_NOACCESS)) || !(mi.Protect & 0xEE))
            return false;
    }
    return true;
}
uint64_t rd64(uint64_t p) { return readable(p, 8) ? *reinterpret_cast<const uint64_t*>(p) : 0; }
uint32_t rd32(uint64_t p) { return readable(p, 4) ? *reinterpret_cast<const uint32_t*>(p) : 0; }
bool inImage(uint64_t p) { return p >= g_lo && p < g_hi; }

#if defined(_WIN32) && defined(_MSC_VER)
bool sigAt(uintptr_t rva, const uint8_t* sig, size_t n) {
    __try {
        const uintptr_t base = reinterpret_cast<uintptr_t>(getGameBase());
        if (!base || !readable(base + rva, n)) return false;
        return memcmp(reinterpret_cast<const void*>(base + rva), sig, n) == 0;
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        return false;
    }
}

bool imageRange() {
    if (g_hi) return true;
    const uint64_t base = reinterpret_cast<uint64_t>(getGameBase());
    if (!readable(base, 0x400)) return false;
    const uint32_t pe = rd32(base + 0x3C);
    const uint32_t size = pe < 0x300 ? rd32(base + pe + 0x18 + 0x38) : 0;  // OptionalHeader.SizeOfImage
    if (!size) return false;
    g_lo = base;
    g_hi = base + size;
    return true;
}

// The script program the game's task builder uses, through TLS slot `slot` (0: that slot isn't the game's).
uint64_t programVia(int slot, int* fault) {
    __try {
        const uint64_t blk = rd64(__readgsqword(0x58) + uint64_t(slot) * 8);
        const uint64_t ctx = blk ? rd64(blk + 0x1478) : 0;
        const uint64_t vt = ctx ? rd64(ctx) : 0;
        const uint64_t f4 = vt && inImage(vt) ? rd64(vt + 0x20) : 0;
        if (!f4 || !inImage(f4)) return 0;
        const uint64_t prog = reinterpret_cast<uint64_t (*)(uint64_t)>(f4)(ctx);
        if (!prog || !readable(prog + 0x144, 12)) return 0;
        const uint32_t count = rd32(prog + 0x144);
        return (count > 0 && count <= 64 && readable(rd64(prog + 0x148), 24)) ? prog : 0;
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        *fault = 1;
        return 0;
    }
}

// The program's token for a task type: the index of the type record (136 bytes each, type hash at +0x10).
uint32_t tokenFor(uint64_t prog, uint64_t typeHash, int* fault) {
    __try {
        const uint64_t tab = rd64(prog + 0x148);
        const uint32_t count = rd32(prog + 0x144);
        for (uint32_t i = 0; i < count && i < 64; ++i) {
            const uint64_t e = tab + uint64_t(i) * 24;
            if (!readable(e, 24)) break;
            const uint64_t head = rd64(e);
            const uint64_t recs = head ? rd64(head + 0x30) : 0;
            const uint32_t first = rd32(e + 0x10), end = rd32(e + 0x14);
            if (!recs || end <= first || end - first > 200000) continue;
            for (uint32_t at = first; at < end; at += 1024) {
                const uint32_t n = (end - at) < 1024 ? (end - at) : 1024;
                const uint64_t blk = recs + uint64_t(at - first) * 136;
                if (!readable(blk, size_t(n) * 136)) break;
                for (uint32_t t = 0; t < n; ++t)
                    if (*reinterpret_cast<const uint64_t*>(blk + uint64_t(t) * 136 + 0x10) == typeHash) return at + t;
            }
        }
        return 0;
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        *fault = 1;
        return 0;
    }
}

uint64_t callCreate(const uint64_t* cells, int n, int* fault) {
    __try {
        nativeInit(kCreateObjectAsync);
        for (int i = 0; i < n; ++i) nativePush64(cells[i]);
        const uint64_t* r = nativeCall();
        return r ? r[0] : 0;
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        *fault = 1;
        return 0;
    }
}

uint32_t pinTask(uint64_t* holder, uint64_t task, int* fault) {
    __try {
        reinterpret_cast<void (*)(void*, void*)>(g_lo + kPinRva)(holder, reinterpret_cast<void*>(task));
        return uint32_t(holder[0]);
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        *fault = 1;
        return 0;
    }
}

bool unpinTask(uint64_t* holder) {
    __try {
        reinterpret_cast<void (*)(void*, void*)>(g_lo + kUnpinRva)(holder, nullptr);
        return true;
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        return false;
    }
}

// Where a pinned task is now (the heap moves objects): heap context [block + 0x1470], slots at +0x1610, stride at
// +0x161C, each slot `object | 1 << 56`. Returns its status byte (+0x12) and fills err, entity a, entity b; -1 not
// there yet, -2 a fault.
int taskState(uint32_t handle, uint64_t* out) {
    __try {
        const uint64_t blk = rd64(__readgsqword(0x58) + uint64_t(g_slot) * 8);
        const uint64_t heap = blk ? rd64(blk + 0x1470) : 0;
        const uint64_t slots = heap ? rd64(heap + 0x1610) : 0;
        const uint32_t stride = heap ? rd32(heap + 0x161C) : 0;
        if (!slots || !stride) return -1;
        const uint64_t at = rd64(slots + uint64_t((handle >> 4) & 0xFFFFFF) * stride) & 0x00FFFFFFFFFFFFFFull;
        if (!at || !readable(at, 0x40)) return -1;
        const uint64_t* q = reinterpret_cast<const uint64_t*>(at);
        out[0] = q[4];
        out[1] = q[5];
        out[2] = q[6];
        return int((q[2] >> 16) & 0xFF);
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        return -2;
    }
}

// Build 1.0.2.1 with the code expected at all three places (checked once).
bool engineReady(std::string* why) {
    if (g_off) { *why = "switched off after a fault this session (ViceHook.log)"; return false; }
    if (getGameVersion() != kBuild) { *why = "only game build 1.0.2.1 is known"; return false; }
    if (!imageRange()) { *why = "the game image wasn't found"; return false; }
    if (g_sigState < 0) {
        g_sigState = sigAt(kPinRva, kPinSig, sizeof kPinSig) && sigAt(kUnpinRva, kUnpinSig, sizeof kUnpinSig) &&
                     sigAt(kHandlerRva, kHandlerSig, sizeof kHandlerSig) ? 1 : 0;
        if (!g_sigState) util::log("props: the game's object creation code isn't the one expected: Object Spawner unavailable");
    }
    if (!g_sigState) { *why = "the game's code isn't the one expected (another build?)"; return false; }
    return true;
}

uint64_t currentProgram(int* fault) {
    if (g_slot >= 0) {
        if (const uint64_t p = programVia(g_slot, fault)) return p;
        if (*fault) return 0;
    }
    const int known = vspawn::slot();  // the slot Kerosene's vehicle / ped creation found, if it ran
    if (known >= 0 && known != g_slot) {
        if (const uint64_t p = programVia(known, fault)) { g_slot = known; return p; }
        if (*fault) return 0;
    }
    for (int k = 0; k < 128; ++k) {
        if (const uint64_t p = programVia(k, fault)) {
            if (k != g_slot) util::log("props: the game's TLS slot is %d", k);
            g_slot = k;
            return p;
        }
        if (*fault) return 0;
    }
    return 0;
}

// The game's own creation, as Kerosene makes vehicles and peds. *viceHook: worth trying ViceHook's spawnObject after
// (no program or token found here); false after a refusal, a fault or a wrong build. Worker fiber (waits).
bool createObject(uint64_t key, Vector3 pos, Object* out, std::string* why, bool* viceHook) {
    *out = Object{};
    *viceHook = false;
    if (!engineReady(why)) return false;
    int fault = 0;
    const uint64_t prog = currentProgram(&fault);
    if (fault) { faulted("finding the script program"); *why = "a fault"; return false; }
    if (!prog) { *why = "no script program found on any TLS slot"; *viceHook = true; return false; }
    const uint32_t token = tokenFor(prog, kObjectTask, &fault);
    if (fault) { faulted("the task type lookup"); *why = "a fault"; return false; }
    if (!token) { *why = "this script program has no object task type"; *viceHook = true; return false; }
    pos._w = 0.f;
    uint64_t cells[11] = {key, 0, 0, 0, 1, 0, 0, 0, 0, 0, token};
    memcpy(&cells[1], &pos, 16);
    const uint64_t task = callCreate(cells, 11, &fault);
    if (fault) { faulted("VI_CREATE_OBJECT_ASYNC"); *why = "a fault"; return false; }
    if (!readable(task, 0x40)) { *why = "the create native returned no task"; return false; }
    uint64_t holder[4] = {};
    const uint32_t handle = pinTask(holder, task, &fault);
    if (fault) { faulted("pinning the task"); *why = "a fault"; return false; }
    if (!handle) { *why = "couldn't hold the task"; return false; }
    for (int frame = 0; frame < kMaxFrames; ++frame) {
        uint64_t r[3] = {};
        const int st = taskState(handle, r);
        if (st == -2) { faulted("reading the task"); *why = "a fault"; return false; }  // left pinned: never release blind
        if (st == 5) {
            if (!unpinTask(holder)) faulted("releasing the task");
            if (r[0]) { *why = "the game refused it"; return false; }
            out->a = r[1];
            out->b = r[2];
            if (!out->valid()) { *why = "the task finished with no object"; return false; }
            return true;
        }
        WAIT(0);
    }
    // A running task must not be released (spawn.cpp: that corrupted the heap in ViceHook's tests): it stays pinned.
    *why = util::fmt("not done after %d frames", kMaxFrames);
    return false;
}
#else
bool engineReady(std::string* why) { *why = "Windows (MSVC) builds only"; return false; }
bool createObject(uint64_t, Vector3, Object* out, std::string* why, bool* viceHook) {
    *out = Object{};
    *viceHook = false;
    return engineReady(why);
}
#endif

std::string availability() {
    std::string why;
    return engineReady(&why) ? std::string("Ready") : "Unavailable: " + why;
}

// ============================================================================================================
//  The catalog: a few names from the research mods, and your own Kerosene\props.txt
// ============================================================================================================
// Names seen in the source mods: VImenu's VISE (Prop_Am_CS_Construction_Lift_01a_Anim, a key it checked against the
// game and the only prop name in the game's program), worldsmith and palmline's ESP tests (the loot and weapon models).
// util::modelKey gives the same 64-bit keys VISE lists. A name this build doesn't know is shown unavailable.
struct Prop {
    std::string category, name, label;
    uint64_t key = 0;
    int8_t state = 0;  // 0 not checked, 1 the game knows it as an object model, -1 it doesn't
};
const char* const kBuiltin[][3] = {
    {"Construction", "Prop_Am_CS_Construction_Lift_01a_Anim", "Construction Lift"},
    {"Money & Drugs", "prop_am_com_cash_pile_pocket_01d", "Cash Pile"},
    {"Money & Drugs", "prop_am_com_drugs_coke_bagged_07a", "Bagged Coke"},
    {"Furniture", "prop_chair_01", "Chair"},
    {"Weapons & Kit", "w_pi_duke_01", "Duke Pistol"},
    {"Weapons & Kit", "w_me_knife_01", "Knife"},
    {"Weapons & Kit", "w_kit_binoculars_01", "Binoculars"},
    {"Weapons & Kit", "w_ammo_9mm_01", "9mm Ammo"},
    {"Weapons & Kit", "w_ar_kozlov_01_mag_01", "Kozlov Magazine"},
};
std::vector<Prop> g_props;
std::vector<std::string> g_cats;
bool g_loaded = false;
int g_fromFile = 0;

uint64_t keyOf(const std::string& s) {
    const bool hex = s.size() > 2 && s[0] == '0' && (s[1] == 'x' || s[1] == 'X');
    return hex ? strtoull(s.c_str() + 2, nullptr, 16) : util::modelKey(s);
}

void addProp(const std::string& cat, const std::string& name, const std::string& label) {
    Prop p;
    p.category = cat.empty() ? std::string("Your Objects") : cat;
    p.name = name;
    p.label = label.empty() ? name : label;
    p.key = keyOf(name);
    if (!p.key) return;
    for (const Prop& q : g_props)
        if (q.key == p.key) return;
    g_props.push_back(p);
    if (std::find(g_cats.begin(), g_cats.end(), p.category) == g_cats.end()) g_cats.push_back(p.category);
}

// Kerosene\props.txt: one object a line, "Category|model_name|Label" (or "model_name", or a 0x key); # comments.
void load() {
    g_props.clear();
    g_cats.clear();
    for (const auto& b : kBuiltin) addProp(b[0], b[1], b[2]);
    const size_t before = g_props.size();
    for (const std::string& raw : util::readLines(util::dataDir() + L"props.txt")) {
        const std::string line = util::trim(raw);
        if (line.empty() || line[0] == '#') continue;
        const std::vector<std::string> f = util::split(line, '|');
        if (f.size() == 1) addProp("", util::trim(f[0]), "");
        else if (f.size() == 2) addProp(util::trim(f[0]), util::trim(f[1]), "");
        else addProp(util::trim(f[0]), util::trim(f[1]), util::trim(f[2]));
        if (g_props.size() >= 2000) break;
    }
    g_fromFile = int(g_props.size() - before);
    g_loaded = true;
}
void ensureLoaded() {
    if (!g_loaded) load();
}

// The game knows the key as a model that isn't a ped or a vehicle (those have their own spawners). UI or worker fiber.
int8_t check(uint64_t key) {
    if (!game::modelValid(key)) return -1;
    return game::modelIsPed(key) || game::modelIsVehicle(key) ? -1 : 1;
}

// ============================================================================================================
//  Spawning, tracking, deleting
// ============================================================================================================
struct Spawned {
    Object e;
    std::string name;
};
std::vector<Spawned> g_spawned;
unsigned g_gen = 0;     // reset() while a spawn job runs: the object it makes is deleted straight away
float g_dist = 4.0f;    // metres ahead of you
bool g_ground = true;   // PLACE_OBJECT_ON_GROUND_PROPERLY after it's made
bool g_freeze = true;   // FREEZE_ENTITY_POSITION: stays where it was put
double g_nextPrune = 0;
constexpr size_t kMaxSpawned = 250;  // tracked at once: each is checked twice a second, and the game has its limits

void prune() {
    g_spawned.erase(std::remove_if(g_spawned.begin(), g_spawned.end(), [](const Spawned& s) { return !game::exists(s.e); }),
                    g_spawned.end());
}
// For the rows' values (drawn every frame): at most twice a second, not one native per object per frame.
void pruneSoon() {
    const double now = util::now();
    if (g_spawned.empty() || now < g_nextPrune) return;
    g_nextPrune = now + 0.5;
    prune();
}

bool removeObject(Object e) {
    if (!game::exists(e)) return true;
    if (e == game::me() || e == game::vehicle()) return false;  // never you or your ride (an object only, but be sure)
    if (yes(ENTITY::IS_ENTITY_ATTACHED(e))) ENTITY::DETACH_ENTITY(e, TRUE, TRUE);
    Entity ref = e;
    if (game::deleteEntity(ref)) return true;
    alignas(16) Entity buf = e;  // DELETE_OBJECT clears the 16-byte reference it's given
    OBJECT::DELETE_OBJECT(reinterpret_cast<Any>(&buf));
    return !game::exists(e);
}

void spawnModel(uint64_t key, const std::string& label) {
    std::string why;
    if (!key) return util::notify("No model to spawn");
    if (!engineReady(&why)) return util::notify("Object Spawner: %s", why.c_str());
    prune();
    if (g_spawned.size() >= kMaxSpawned)
        return util::notify("%zu objects of yours are out: delete some first", g_spawned.size());
    const unsigned gen = g_gen;
    const float dist = g_dist;
    const bool ground = g_ground, freeze = g_freeze;
    jobs::post("Spawning an object", [key, label, gen, dist, ground, freeze] {
        const Ped me = game::me();
        if (!game::exists(me)) return util::notify("No character to spawn it in front of");
        if (check(key) < 0)
            return util::notify("\"%s\" isn't an object model in this game build (key 0x%016llX)", label.c_str(), (unsigned long long)key);
        const float heading = game::heading(me);
        Vector3 at = game::offset(me, 0.f, dist, 0.f);
        const Vector3 mine = game::coords(me);
        float z = 0;
        if (game::groundZ(at, &z) && std::fabs(z - (mine.z - 1.f)) < 4.f) at.z = z;  // the ground near your feet, not a roof
        else at.z = mine.z - 1.f;
        const bool loaded = game::loadModel(key, 5000);  // the task streams it too; a loaded model is just quicker
        Object o;
        std::string why;
        bool viceHook = false;
        bool ok = createObject(key, at, &o, &why, &viceHook);
        if (!ok && viceHook) {
            util::log("props: create 0x%016llX: %s; trying ViceHook's spawnObject", (unsigned long long)key, why.c_str());
            ok = spawnObject(key, at, &o) && o.valid();
            if (!ok) why = "ViceHook's spawnObject refused it too (ViceHook.log)";
        }
        game::releaseModel(key);
        if (!ok || !game::exists(o)) {
            util::log("props: \"%s\" 0x%016llX not made (model loaded %d): %s", label.c_str(), (unsigned long long)key, loaded,
                      why.c_str());
            return util::notify("Couldn't spawn \"%s\": %s", label.c_str(), why.empty() ? "the game refused it" : why.c_str());
        }
        if (g_gen != gen) {  // Turn Everything Off / Unload while it was being made
            removeObject(o);
            return;
        }
        ENTITY::SET_ENTITY_AS_MISSION_ENTITY(o, TRUE, TRUE);  // so the game doesn't stream it away
        ENTITY::SET_ENTITY_VISIBLE(o, TRUE);                  // the async create can leave entities hidden
        ENTITY::SET_ENTITY_HEADING(o, heading);
        if (ground) OBJECT::PLACE_OBJECT_ON_GROUND_PROPERLY(o, FALSE, FALSE);
        if (freeze) ENTITY::FREEZE_ENTITY_POSITION(o, TRUE);
        g_spawned.push_back({o, label});
        util::log("props: spawned \"%s\" (0x%016llX), %zu of yours out", label.c_str(), (unsigned long long)key, g_spawned.size());
        util::notify("Spawned %s", label.c_str());
    });
}

void attachLast(bool toVehicle) {
    prune();
    if (g_spawned.empty()) return util::notify("No object of yours is out");
    const Object o = g_spawned.back().e;
    const Entity parent = toVehicle ? Entity(game::vehicle()) : Entity(game::me());
    if (!game::exists(parent)) return util::notify(toVehicle ? "You're not in a vehicle" : "No character");
    if (yes(ENTITY::IS_ENTITY_ATTACHED(o))) ENTITY::DETACH_ENTITY(o, TRUE, TRUE);
    ENTITY::FREEZE_ENTITY_POSITION(o, FALSE);
    // Bone 0 (the root). GotTwoApples' "Vehicle Roof" preset (0, 0, 1.35); for you, in front of your waist.
    const Vector3 off = toVehicle ? game::vec(0.f, 0.f, 1.35f) : game::vec(0.f, 0.6f, 0.2f);
    ENTITY::ATTACH_ENTITY_TO_ENTITY(o, parent, 0, off, game::vec(0.f, 0.f, 0.f), FALSE, FALSE, FALSE, TRUE, 2);
    util::notify(yes(ENTITY::IS_ENTITY_ATTACHED(o)) ? "Attached %s" : "Couldn't attach %s", g_spawned.back().name.c_str());
}

void detachLast() {
    prune();
    if (g_spawned.empty()) return util::notify("No object of yours is out");
    const Object o = g_spawned.back().e;
    if (!yes(ENTITY::IS_ENTITY_ATTACHED(o))) return util::notify("%s isn't attached", g_spawned.back().name.c_str());
    ENTITY::DETACH_ENTITY(o, TRUE, TRUE);
    util::notify("Detached %s", g_spawned.back().name.c_str());
}

void deleteLast() {
    prune();
    if (g_spawned.empty()) return util::notify("No object of yours is out");
    const Spawned s = g_spawned.back();
    if (!removeObject(s.e)) return util::notify("Couldn't delete %s", s.name.c_str());
    g_spawned.pop_back();
    util::notify("Deleted %s", s.name.c_str());
}

int deleteAll() {
    int n = 0;
    std::vector<Spawned> left;
    for (const Spawned& s : g_spawned) {
        if (!game::exists(s.e)) continue;
        if (removeObject(s.e)) ++n;
        else left.push_back(s);
    }
    g_spawned = left;
    return n;
}

void copyAimed() {
    const Entity e = game::aimedEntity();
    if (!game::exists(e) || !yes(ENTITY::IS_ENTITY_AN_OBJECT(e)))
        return util::notify("Aim at an object first (free aim with a weapon out), then press this");
    const uint64_t key = game::modelOf(e);
    if (!key) return util::notify("Couldn't read that object's model");
    std::string label = util::fmt("0x%016llX", (unsigned long long)key);
    for (const Prop& p : g_props)
        if (p.key == key) label = p.label;
    spawnModel(key, label);
}

// ============================================================================================================
//  Pages
// ============================================================================================================
int g_page = -1, g_catPage = -1;
int g_cat = -1;  // the category the list page shows; -1 every object

void searchIn(int menuId) {
    ui::textInput("Search objects (part of a name):", ui::get(menuId).filter, [menuId](const std::string& s) {
        ui::get(menuId).filter = util::trim(s);
        ui::refresh();
    });
}

void buildList(ui::Menu& m) {
    ensureLoaded();
    const bool all = g_cat < 0 || g_cat >= int(g_cats.size());
    m.title = all ? std::string("All Objects") : g_cats[size_t(g_cat)];
    m.action("Search...", "Filter this list by part of a name.", [] { searchIn(ui::currentMenu()); })
        .val([] { const std::string& f = ui::get(ui::currentMenu()).filter; return f.empty() ? std::string("(type)") : "\"" + f + "\""; })
        .exp();
    if (!m.filter.empty())
        m.action("Clear Search", "Show the whole list again.", [] { ui::get(ui::currentMenu()).filter.clear(); ui::refresh(); }).exp();
    const std::string f = util::lower(m.filter);
    int checks = 0;
    for (Prop& p : g_props) {
        if (!all && p.category != g_cats[size_t(g_cat)]) continue;
        if (!f.empty() && util::lower(p.label).find(f) == std::string::npos && util::lower(p.name).find(f) == std::string::npos) continue;
        if (p.state == 0 && checks < 300) {
            p.state = check(p.key);
            ++checks;
        }
        const uint64_t key = p.key;
        const std::string label = p.label;
        const char* st = p.state > 0 ? "known to this game" : p.state < 0 ? "NOT an object model in this game build" : "not checked yet";
        m.action(label, util::fmt("Spawn it in front of you. Model \"%s\", key 0x%016llX, %s.", p.name.c_str(), (unsigned long long)key, st),
                 [key, label] { spawnModel(key, label); })
            .exp();
        if (p.state < 0) m.na();
    }
}

void buildPage(ui::Menu& m) {
    ensureLoaded();
    m.info("Object Spawner", "Whether objects can be made here: game build 1.0.2.1, the game's code checked first.",
           [] { return availability(); })
        .exp();
    for (size_t c = 0; c < g_cats.size(); ++c) {
        int n = 0;
        for (const Prop& p : g_props) n += p.category == g_cats[c] ? 1 : 0;
        const int ci = int(c);
        m.link(g_cats[c], g_catPage, util::fmt("%d objects. Select one to spawn it in front of you.", n), [ci] {
             g_cat = ci;
             ui::get(g_catPage).filter.clear();
         })
            .val([n] { return util::fmt("%d", n); })
            .exp();
    }
    m.link("All Objects", g_catPage, "Every object in the list, with a search.", [] {
         g_cat = -1;
         ui::get(g_catPage).filter.clear();
     })
        .val([] { return util::fmt("%zu", g_props.size()); })
        .exp()
        .action("Spawn by Model Name...", "Type an object's model name (e.g. prop_chair_01) or its 64-bit key (0x...).", [] {
            ui::textInput("Object model name or 0x key:", "", [](const std::string& typed) {
                const std::string s = util::trim(typed);
                if (!s.empty()) spawnModel(keyOf(s), s);
            });
        })
        .exp()
        .action("Spawn a Copy of What You Aim At", "Free aim at an object (a weapon out) and press: the same model is spawned "
                "in front of you.", [] { copyAimed(); })
        .exp()
        .real("Distance Ahead", &g_dist, 1.5f, 20.f, 0.5f, "%.1f m", "How far in front of you objects appear.")
        .exp()
        .toggle("Place on Ground", &g_ground, "Settle each new object on the ground the game's way (PLACE_OBJECT_ON_GROUND_PROPERLY).")
        .exp()
        .toggle("Frozen in Place", &g_freeze, "New objects stay exactly where they're put (no physics); off: they aren't held, so props with physics can fall and be pushed.")
        .exp()
        .action("Attach Last to You", "The last object you spawned, carried in front of you.", [] { attachLast(false); })
        .exp()
        .action("Attach Last to Your Vehicle", "The last object you spawned, on the roof of the vehicle you're in.", [] { attachLast(true); })
        .exp()
        .action("Detach Last", "Lets the last object go where it is.", [] { detachLast(); })
        .exp()
        .action("Delete Last Spawned", "Remove the last object this spawner made.", [] { deleteLast(); })
        .val([] {
            pruneSoon();
            return g_spawned.empty() ? std::string() : g_spawned.back().name;
        })
        .exp()
        .action("Delete All Spawned", "Remove every object this spawner made that is still in the world.", [] {
            prune();
            const int n = deleteAll();
            util::notify(n ? "Deleted %d object%s" : "No object of yours to delete", n, i18n::plural(n));
        })
        .val([] {
            pruneSoon();
            return g_spawned.empty() ? std::string() : util::fmt("%zu", g_spawned.size());
        })
        .exp()
        .action("Reload props.txt", "Re-read Kerosene\\props.txt: one object a line, \"Category|model_name|Label\" (or just "
                "model_name, or a 0x key).", [] {
            load();
            ui::refresh();
            util::notify("Objects: %zu (%d from props.txt)", g_props.size(), g_fromFile);
        })
        .exp();
}

}  // namespace

void rows(ui::Menu& m) {
    if (g_page < 0) {
        g_page = ui::create("Object Spawner");
        g_catPage = ui::create("Objects");
        ui::get(g_page).rebuild = [](ui::Menu& p) { buildPage(p); };
        ui::get(g_catPage).rebuild = [](ui::Menu& p) { buildList(p); };
        ui::get(g_catPage).remember = false;  // only actions there
    }
    m.link("Object Spawner", g_page, "Props and objects in front of you: a list (plus your own props.txt), any model by name, "
           "a copy of what you aim at; attach the last one to you or your vehicle, delete them.")
        .exp();
}

void tick(double now) {
    if (g_spawned.empty() || now < g_nextPrune) return;
    g_nextPrune = now + 0.5;
    prune();
}

void reset() {
    ++g_gen;
    const int n = deleteAll();
    if (n) util::log("props: reset deleted %d object%s", n, n == 1 ? "" : "s");
    g_spawned.clear();
}

}  // namespace more_props
