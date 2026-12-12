// Kerosene - more teleports and weapon options.
//
// Teleport: Teleport to Mission Objective (the end of the mission's GPS route), Teleport to Nearest Road, Nudge Forward /
// Nudge Up (to get unstuck), Auto-Teleport to Waypoint. Weapons: Remove All Weapons, weapon wear (clean, no wear, soot /
// dirt / rust), Infinite Ammo (All Weapons), and more gun modes (nuke rounds, airstrike, vehicle cannon, freeze gun,
// launch gun) with a filter that leaves mission characters alone.
//
// The methods (which natives, their arguments and their order) come from GPL-3.0 mods, each named at its feature:
// worldsmith by worldsmithh (github.com/worldsmithh/WorldSmithTrainerVI), VImenu by PEVsufferer
// (github.com/PEVsufferer/VImenu), GotTwoApples by TideOPL (github.com/TideOPL/GotTwoApples) and palmline by Raxu14
// (github.com/Raxu14/palmline); see release/THIRD-PARTY.txt. This C++ is Kerosene's own. Landings go through
// teleport.cpp (teleport::go), so every jump here is safe and can be undone with Undo Last Teleport.
#include "kerosene.h"
#include "more_tpweap.h"

#include <algorithm>
#include <cmath>
#include <cstring>

namespace more_tpweap {
namespace {

bool b8(uint64_t c) { return (c & 0xFF) != 0; }
bool finite3(const Vector3& v) { return std::isfinite(v.x) && std::isfinite(v.y) && std::isfinite(v.z); }
bool zero3(const Vector3& v) { return v.x == 0.f && v.y == 0.f && v.z == 0.f; }
float flatDist(const Vector3& a, const Vector3& b) { return std::hypot(a.x - b.x, a.y - b.y); }

constexpr uint32_t kUnarmed = 0x5595784Fu;  // what GET_CURRENT_PED_WEAPON reports with empty hands (weapons.cpp)

uint32_t weaponInHand(const Ped& p) {
    alignas(16) uint64_t out[2] = {};
    WEAPON::GET_CURRENT_PED_WEAPON(p, reinterpret_cast<Any>(out), 0, FALSE);
    return uint32_t(out[0]);
}

void landAt(Vector3 to, const char* label) {
    teleport::Request r;
    r.to = to;
    r.mode = teleport::Mode::Ground;  // to.z is the height hint: tried first, then the ground there
    r.label = label;
    teleport::go(r);
}

// ---- Teleport to Mission Objective ----------------------------------------------------------------------------
// method: worldsmith by worldsmithh, core/src/spawn.rs (route_end, MISSION_GPS_SLOTS): the first of GPS slots 1-3 that
// has a route (HAS_ROUTE_IN_GPS_SLOT), then the last end point of that route (_GET_LAST_END_POINT_OF_ROUTE_IN_GPS_SLOT,
// distance cell primed with -0.001), rejected when not finite or (0, 0, 0); landed on the ground there.
bool routeEnd(Vector3* out, int* slotOut) {
    for (int slot = 1; slot <= 3; ++slot) {
        if (!b8(uint64_t(uint32_t(ENTITY::_0xA62271C0366ECBA9(slot))))) continue;  // HAS_ROUTE_IN_GPS_SLOT
        const float d0 = -0.001f;
        uint64_t dist = 0;
        std::memcpy(&dist, &d0, 4);
        alignas(16) float at[4] = {}, dir[4] = {};
        ENTITY::_0x249A764B1F4692DB(slot, reinterpret_cast<Any>(&dist), reinterpret_cast<Any>(at), reinterpret_cast<Any>(dir), 1);
        const Vector3 v = game::vec(at[0], at[1], at[2]);
        if (!finite3(v) || zero3(v)) continue;
        *out = v;
        *slotOut = slot;
        return true;
    }
    return false;
}

void toMissionObjective() {
    if (teleport::busy()) return util::notify("Still teleporting");
    Vector3 to;
    int slot = 0;
    if (!routeEnd(&to, &slot)) return util::notify("No mission route on the GPS");
    util::log("more_tpweap: mission objective from GPS slot %d at %.1f, %.1f, %.1f", slot, to.x, to.y, to.z);
    landAt(to, "the mission objective");
}

// ---- Teleport to Nearest Road ---------------------------------------------------------------------------------
// method: worldsmith by worldsmithh, core/src/travel.rs (road_node, nearest_road): a 0x50-byte, 16-byte-aligned query
// (position as a script vector at 0, radius at 0x10, node flags 0xFFFFFFFF without 0x2000 at 0x38, 3.0 at 0x40, 2.0 at
// 0x44) to _FIND_CLOSEST_VEHICLE_NODE, then GET_VEHICLE_NODE_POSITION of the id it gives. If that native isn't there,
// GET_CLOSEST_VEHICLE_NODE_WITH_HEADING, the one Kerosene's On the Road spawns use (vehicles.cpp).
constexpr float kRoadRadius = 300.f;
constexpr uint64_t kFindNode = 0x079672557DDCDDD8ull, kNodePos = 0xDB211E0471728D00ull, kClosestNode = 0x34DBCCABDC3002B3ull;

bool roadNear(const Vector3& from, Vector3* out) {
    if (game::nativeOk(kFindNode) && game::nativeOk(kNodePos)) {
        alignas(16) uint8_t q[0x50] = {};
        const Vector3 at = game::vec(from.x, from.y, from.z);
        std::memcpy(q, &at, 16);
        const float radius = kRoadRadius, a = 3.0f, b = 2.0f;
        const uint32_t flags = 0xFFFFFFFFu & ~0x2000u;
        std::memcpy(q + 0x10, &radius, 4);
        std::memcpy(q + 0x38, &flags, 4);
        std::memcpy(q + 0x40, &a, 4);
        std::memcpy(q + 0x44, &b, 4);
        const int id = TASK::_0x079672557DDCDDD8(reinterpret_cast<Any>(q));  // _FIND_CLOSEST_VEHICLE_NODE
        if (id != -1) {
            alignas(16) float pos[4] = {};
            PATHFIND::GET_VEHICLE_NODE_POSITION(id, reinterpret_cast<Any>(pos));
            const Vector3 n = game::vec(pos[0], pos[1], pos[2]);
            if (finite3(n) && !zero3(n)) { *out = n; return true; }
        }
    }
    if (game::nativeOk(kClosestNode)) {
        alignas(16) float pos[8] = {};
        alignas(16) float hdg[4] = {};
        if (PATHFIND::GET_CLOSEST_VEHICLE_NODE_WITH_HEADING(from, reinterpret_cast<Any>(pos), reinterpret_cast<Any>(hdg), 1, 3.0f, FALSE)) {
            const Vector3 n = game::vec(pos[0], pos[1], pos[2]);
            if (finite3(n) && !zero3(n)) { *out = n; return true; }
        }
    }
    return false;
}

void toNearestRoad() {
    if (teleport::busy()) return util::notify("Still teleporting");
    const Entity e = game::mover();
    if (!game::exists(e)) return util::notify("Can't teleport right now");
    const Vector3 here = game::coords(e);
    Vector3 n;
    if (!roadNear(here, &n) || flatDist(n, here) > kRoadRadius) return util::notify("No road within 300 m");
    const float d = flatDist(n, here);
    if (d < 3.f) return util::notify("You're on the road already");
    util::log("more_tpweap: nearest road %.1f, %.1f, %.1f (%.0f m)", n.x, n.y, n.z, d);
    landAt(n, "the nearest road");
}

// ---- Nudge Forward / Nudge Up ---------------------------------------------------------------------------------
// method: VImenu by PEVsufferer, src/sandbox.cpp (the vehicle you're in, else you; your position plus the forward
// vector, or straight up, times the distance) and worldsmith by worldsmithh, core/src/menu.rs (forward kept level, and
// a car moved forward is put back on its wheels with SET_VEHICLE_ON_GROUND_PROPERLY). Undo Last Teleport comes back.
int g_nudge = 5;

void nudge(bool up) {
    if (teleport::busy()) return util::notify("Still teleporting");
    if (freecam::active()) return util::notify("Turn the freecam off first");
    const Entity e = game::mover();
    if (!game::exists(e)) return;
    const Vector3 at = game::coords(e);
    const float dist = float(std::max(1, g_nudge));
    Vector3 to = at;
    if (up) {
        to.z += dist;
    } else {
        Vector3 f = ENTITY::GET_ENTITY_FORWARD_VECTOR(e);
        float l = std::hypot(f.x, f.y);
        if (!std::isfinite(l) || l < 0.01f) {  // no usable forward vector: from the heading (radians)
            const float h = game::heading(e);
            f = game::vec(-std::sin(h), std::cos(h), 0.f);
            l = 1.f;
        }
        to.x += f.x / l * dist;
        to.y += f.y / l * dist;
    }
    bookmarks::rememberSpot();
    game::teleport(e, to);
    const Vehicle v = game::vehicle();
    if (!up && v.valid() && v == e) VEHICLE::SET_VEHICLE_ON_GROUND_PROPERLY(v, FALSE, 0, FALSE);
}

// ---- Auto-Teleport to Waypoint --------------------------------------------------------------------------------
// method: GotTwoApples by TideOPL, src/hook.rs (step_auto_tp_waypoint): every few frames the waypoint is read; a new
// one (more than 3 m from the last one taken) takes you there with the safe landing, unless you're already within 20 m;
// clearing the waypoint forgets it. The waypoint already on the map when the option comes on is left alone.
bool g_autoWp = false;
bool g_wpArm = true;   // take the waypoint there now as seen (the option just came on)
bool g_wpHave = false;
Vector3 g_wp{};
double g_wpNext = 0;

void autoWaypoint(double now) {
    if (now < g_wpNext) return;
    g_wpNext = now + 0.07;
    const bool active = HUD::IS_WAYPOINT_ACTIVE() != FALSE;
    const Vector3 w = active ? MAP::_GET_WAYPOINT_COORDS() : Vector3{};
    const bool ok = active && std::isfinite(w.x) && std::isfinite(w.y);
    if (g_wpArm) {
        g_wpArm = false;
        g_wpHave = ok;
        g_wp = w;
        return;
    }
    if (!ok) { g_wpHave = false; return; }
    if (g_wpHave && flatDist(w, g_wp) < 3.f) return;
    if (teleport::busy() || jobs::busy()) return;  // tried again in a moment
    g_wpHave = true;
    g_wp = w;
    if (freecam::active()) return;
    if (vautodrive::active()) return;  // Auto Drive drives to a new waypoint itself (autodrive.cpp): no jump mid-drive
    const Entity e = game::mover();
    if (!game::exists(e) || flatDist(game::coords(e), w) < 20.f) return;
    landAt(w, "the waypoint");
}

// ---- Remove All Weapons ---------------------------------------------------------------------------------------
// method: VImenu by PEVsufferer, src/sandbox.cpp: _REMOVE_PED_ALL_WEAPONS (0x85733301156C236F, ped, TRUE, FALSE); for
// what's left, _REMOVE_PED_WEAPONS_OF_TYPE (0xEA2BB98924C11E6C) per carry class (1 one-of-a-kind, 2 handgun, 3 long gun:
// Kerosene's own research, weapons.cpp), then empty hands with SET_CURRENT_PED_WEAPON. Worker fiber: it waits for the
// game to report each step.
double g_removeArmed = 0;
bool g_removing = false;

void removeAllWeapons() {
    Ped p = game::me();
    if (!game::exists(p)) { g_removing = false; return; }
    std::vector<uint32_t> left = weapons::carriedList(p);
    const size_t before = left.size();
    if (before == 0) { g_removing = false; return util::notify("You carry no weapons"); }
    _UNNAMED::_0x85733301156C236F(p, TRUE, FALSE);
    for (int f = 0; f < 30; f += 5) {
        for (int i = 0; i < 5; ++i) WAIT(0);
        left = weapons::carriedList(p);
        if (left.empty()) break;
    }
    for (int round = 0; round < 8 && !left.empty(); ++round) {
        for (int cls = 1; cls <= 3; ++cls) _UNNAMED::_0xEA2BB98924C11E6C(p, cls, Any(1));
        for (int i = 0; i < 6; ++i) WAIT(0);
        left = weapons::carriedList(p);
    }
    uint32_t fists = WEAPON::_GET_DEFAULT_UNARMED_WEAPON_HASH(p);  // empty hands the way asplayer.cpp does it
    if (!fists) fists = kUnarmed;
    WEAPON::SET_CURRENT_PED_WEAPON(p, fists, TRUE, 0, FALSE, FALSE, 0);
    g_removing = false;
    if (left.empty()) util::notify("All %zu weapons removed", before);
    else util::notify("%zu of %zu weapons removed (the game kept the rest)", before - left.size(), before);
}

// ---- Weapon wear ----------------------------------------------------------------------------------------------
// method: worldsmith by worldsmithh, core/src/weapons.rs (clean, toggle_wear, on_shot): soot, dirt and rust of the
// weapon in hand set through the ped (SET_WEAPON_SOOT 0x13271B19192BEE83, SET_WEAPON_DIRT 0x73406ED11F4030B6,
// SET_WEAPON_RUST 0xD24BF2C8F2E87588), and SET_WEAPON_NEVER_DEGRADE 0x778A1EDA835E6355 sent again for each weapon
// that comes into your hands. (GotTwoApples by TideOPL does the same through the weapon component in memory.)
bool g_noWear = false;
float g_soot = 0.f, g_dirt = 0.f, g_rust = 0.f;
Ped g_wearPed{};          // the ped No Weapon Wear was sent for (to switch it back off)
uint32_t g_wearWeapon = 0;  // the weapon in hand it was last sent for
double g_wearNext = 0;

bool armed(const Ped& p, uint32_t* w) {
    *w = weaponInHand(p);
    return *w != 0 && *w != kUnarmed;
}

void setWear(float soot, float dirt, float rust, const char* what) {
    const Ped p = game::me();
    uint32_t w;
    if (!game::exists(p) || !armed(p, &w)) return util::notify("Take a weapon in your hands first");
    _UNNAMED::_0x13271B19192BEE83(p, soot);  // SET_WEAPON_SOOT
    VEHICLE::_0x73406ED11F4030B6(p, dirt);   // SET_WEAPON_DIRT
    _UNNAMED::_0xD24BF2C8F2E87588(p, rust);  // SET_WEAPON_RUST
    if (what) util::notify("%s", what);
}

void wearTick(double now, const Ped& p) {
    if (g_noWear) {
        if (now < g_wearNext) return;
        g_wearNext = now + 0.25;
        uint32_t w;
        if (!armed(p, &w)) return;
        if (w == g_wearWeapon && p == g_wearPed) return;
        VEHICLE::_0x778A1EDA835E6355(p, TRUE);  // SET_WEAPON_NEVER_DEGRADE
        g_wearPed = p;
        g_wearWeapon = w;
    } else if (g_wearPed.valid()) {
        if (game::exists(g_wearPed)) VEHICLE::_0x778A1EDA835E6355(g_wearPed, FALSE);  // the weapon in hand wears again
        g_wearPed = Ped{};
        g_wearWeapon = 0;
    }
}

// ---- Infinite Ammo (All Weapons) ------------------------------------------------------------------------------
// method: VImenu by PEVsufferer, src/sandbox.cpp: _SET_PED_INFINITE_AMMO_ALL (0xB97496400434A90C, ped, TRUE) while on,
// once with FALSE when switched off.
bool g_infAll = false;
Ped g_infPed{};
double g_infNext = 0;

void infiniteTick(double now, const Ped& p) {
    if (g_infAll) {
        if (now < g_infNext && p == g_infPed) return;
        g_infNext = now + 0.25;
        if (g_infPed.valid() && g_infPed != p && game::exists(g_infPed)) WEAPON::_0xB97496400434A90C(g_infPed, FALSE);
        WEAPON::_0xB97496400434A90C(p, TRUE);
        g_infPed = p;
    } else if (g_infPed.valid()) {
        if (game::exists(g_infPed)) WEAPON::_0xB97496400434A90C(g_infPed, FALSE);
        g_infPed = Ped{};
    }
}

// ---- More gun modes -------------------------------------------------------------------------------------------
// Each shot (IS_PED_SHOOTING), at most once per mode's gap:
//  * Nuke Rounds, Airstrike, Vehicle Cannon - method: worldsmith by worldsmithh, core/src/weapons.rs (on_shot, cannon):
//    a line probe from the camera; nuke: explosion type 55 where it lands plus 8 more on a 12 m ring (1.5 s apart, not
//    within 30 m of you); airstrike: 5 type-0 blasts in a cross 4.5 m apart (not within 6 m); cannon: a car made 6 m
//    ahead along your aim and given 45 m/s that way, the last 6 kept (older ones nobody sits in are deleted).
//  * Freeze Gun, Launch Gun - method: palmline by Raxu14, core/src/aim.rs: the entity you free-aim at
//    (GET_ENTITY_PLAYER_IS_FREE_AIMING_AT), else your lock-on target (GET_PLAYER_TARGET_ENTITY); never you, and mission
//    entities skipped. Freeze toggles FREEZE_ENTITY_POSITION; launch lets a ped ragdoll and sends it up at 30 m/s.
//    Kerosene falls back to what the shot hit when nothing is aimed at. Palmline's IS_ENTITY_A_MISSION_ENTITY filter
//    can't be used: in GTA VI it is true for the ambient population too (world.cpp, tested in game), so a story
//    mission's own people and vehicles are told by their population type (7 = mission), as World's Clear Area does.
// (Delete People is Kerosene's Delete Gun already: Impact Effect.)
enum GunMode { kOff, kNuke, kAirstrike, kCannon, kFreeze, kLaunch };
const std::vector<std::string> kGunNames = {"Off", "Nuke Rounds", "Airstrike", "Vehicle Cannon", "Freeze Gun", "Launch Gun"};
int g_gun = kOff;
bool g_spareMission = true;
double g_gunNext = 0;
bool g_wasShooting = false;
std::vector<Entity> g_frozen;      // frozen by the Freeze Gun: unfrozen when it goes off
std::vector<Vehicle> g_cannonCars;  // the Vehicle Cannon's cars, oldest first
bool g_cannonBusy = false;

constexpr uint64_t kCannonCar = 0x2E0B7176D1978A5Cull;  // worldsmith's cannon model
constexpr uint64_t kPlayerTargetEntity = 0x6637598F5199C222ull;  // PLAYER::GET_PLAYER_TARGET_ENTITY
constexpr uint32_t kPopMission = 7;  // GET_ENTITY_POPULATION_TYPE of a story mission's own entity (world.cpp)
constexpr size_t kCannonKeep = 6;

bool aimProbe(Vector3* at, Entity* hit) {
    const Vector3 from = CAM::GET_GAMEPLAY_CAM_COORD();
    const Vector3 d = game::rotToDir(CAM::GET_GAMEPLAY_CAM_ROT(2));
    const Vector3 to = game::vec(from.x + d.x * 500.f, from.y + d.y * 500.f, from.z + d.z * 500.f);
    const int h = SHAPETEST::START_EXPENSIVE_SYNCHRONOUS_SHAPE_TEST_LOS_PROBE(from, to, -1, game::me(), 7);
    alignas(16) uint64_t didHit[2] = {}, end[2] = {}, normal[2] = {}, ent[2] = {};
    const Hash st = SHAPETEST::GET_SHAPE_TEST_RESULT(h, reinterpret_cast<Any>(didHit), reinterpret_cast<Any>(end),
                                                     reinterpret_cast<Any>(normal), reinterpret_cast<Any>(ent), FALSE);
    if (st != 2 || !b8(didHit[0])) return false;
    std::memcpy(at, end, sizeof(Vector3));
    at->_w = 0.f;
    if (hit) { hit->a = ent[0]; hit->b = ent[1]; }
    return finite3(*at);
}

bool occupied(const Vehicle& v) {
    if (v == game::vehicle()) return true;
    if (!b8(uint64_t(uint32_t(VEHICLE::IS_VEHICLE_SEAT_FREE(v, -1))))) return true;
    return VEHICLE::GET_VEHICLE_NUMBER_OF_PASSENGERS(v) > 0;
}

// What the Freeze and Launch guns act on: what you aim at, your lock-on target, else what the shot hit.
Entity gunTarget(const Entity& shotHit) {
    Entity t = game::aimedEntity();
    if (!game::exists(t) && game::nativeOk(kPlayerTargetEntity)) {
        Entity lock;
        if (PLAYER::GET_PLAYER_TARGET_ENTITY(game::player(), reinterpret_cast<Any>(&lock))) t = lock;
    }
    if (!game::exists(t)) t = shotHit;
    if (!game::exists(t) || t == game::me()) return Entity{};
    if (t == game::vehicle()) return Entity{};
    if (g_spareMission && !game::spawnedByKerosene(t) && ENTITY::GET_ENTITY_POPULATION_TYPE(t) == kPopMission) return Entity{};
    return t;
}

void unfreezeAll() {
    for (const Entity& e : g_frozen)
        if (game::exists(e)) ENTITY::FREEZE_ENTITY_POSITION(e, FALSE);
    g_frozen.clear();
}

void boom(const Vector3& at, int type, float scale, float shake) { FIRE::ADD_EXPLOSION(at, type, scale, TRUE, FALSE, shake); }

void fireCannon() {
    if (g_cannonBusy) return;
    const Ped me = game::me();
    if (!game::exists(me)) return;
    const Vector3 d = game::rotToDir(CAM::GET_GAMEPLAY_CAM_ROT(2));
    const float n = std::max(1e-3f, std::hypot(d.x, d.y));
    const float fx = d.x / n, fy = d.y / n;
    const Vector3 mine = game::coords(me);
    const Vector3 at = game::vec(mine.x + fx * 6.f, mine.y + fy * 6.f, mine.z + 0.5f + d.z * 6.f);
    const float heading = std::atan2(-fx, fy);  // forward is (-sin h, cos h)
    const Vector3 vel = game::vec(d.x * 45.f, d.y * 45.f, d.z * 45.f);
    g_cannonBusy = true;
    if (!jobs::post("Vehicle Cannon", [at, heading, vel] {
            uint64_t key = kCannonCar;
            if (!game::loadModel(key, 3000)) {
                game::releaseModel(key);
                key = util::modelKey("carbonizzare");  // a car every 1.0.2.1 has (data\vehicles.txt)
                game::loadModel(key, 3000);
            }
            Vehicle v;
            const bool ok = game::createVehicle(key, at, heading, &v);
            game::releaseModel(key);
            if (!ok) { g_cannonBusy = false; return util::notify("The cannon couldn't make a car"); }
            for (int i = 0; i < 3 && game::exists(v); ++i) {
                ENTITY::SET_ENTITY_VELOCITY(v, vel);
                WAIT(0);
            }
            if (game::exists(v)) ENTITY::SET_ENTITY_VELOCITY(v, vel);
            g_cannonCars.push_back(v);
            // Keep the last few; older ones nobody sits in go.
            g_cannonCars.erase(std::remove_if(g_cannonCars.begin(), g_cannonCars.end(), [](const Vehicle& c) { return !game::exists(c); }),
                               g_cannonCars.end());
            while (g_cannonCars.size() > kCannonKeep) {
                Vehicle old = g_cannonCars.front();
                g_cannonCars.erase(g_cannonCars.begin());
                if (!occupied(old)) game::deleteEntity(old);
            }
            g_cannonBusy = false;
        }))
        g_cannonBusy = false;
}

void onShot(double now) {
    if ((g_gun == kNuke || g_gun == kAirstrike) && weapons::impactMode() == 3) {  // the Teleport Gun would land you in the blast
        g_gunNext = now + 0.5;
        return util::toast("Turn the Teleport Gun (Impact Effect) off to use this");
    }
    const Ped me = game::me();
    const Vector3 mine = game::coords(me);
    Vector3 at{};
    Entity hit;
    switch (g_gun) {
    case kNuke: {
        g_gunNext = now + 0.08;  // a miss (the sky) or too close: the 500 m probe isn't run again every frame
        if (!aimProbe(&at, &hit)) return;
        if (game::dist(at, mine) <= 30.f) { g_gunNext = now + 0.5; return util::toast("Too close for a nuke (30 m)"); }
        g_gunNext = now + 1.5;
        boom(at, 55, 1.0f, 1.0f);
        for (int k = 0; k < 8; ++k) {
            const float a = float(k) * 0.785398f;
            boom(game::vec(at.x + 12.f * std::cos(a), at.y + 12.f * std::sin(a), at.z), 55, 1.0f, 0.5f);
        }
        break;
    }
    case kAirstrike: {
        g_gunNext = now + 0.08;
        if (!aimProbe(&at, &hit) || game::dist(at, mine) <= 6.f) return;
        g_gunNext = now + 0.25;
        const float off[5][2] = {{0, 0}, {4.5f, 0}, {-4.5f, 0}, {0, 4.5f}, {0, -4.5f}};
        for (const auto& o : off) boom(game::vec(at.x + o[0], at.y + o[1], at.z + 0.3f), 0, 1.25f, 0.5f);
        break;
    }
    case kCannon:
        g_gunNext = now + 1.0;
        fireCannon();
        break;
    case kFreeze: case kLaunch: {
        if (!g_wasShooting) aimProbe(&at, &hit);  // only the first shot of a burst picks
        else return;
        const Entity t = gunTarget(hit);
        if (!t.valid()) return;
        g_gunNext = now + 0.3;
        if (g_gun == kFreeze) {
            auto it = std::find(g_frozen.begin(), g_frozen.end(), t);
            if (it != g_frozen.end()) {
                ENTITY::FREEZE_ENTITY_POSITION(t, FALSE);
                g_frozen.erase(it);
                util::toast("Unfrozen");
            } else {
                ENTITY::FREEZE_ENTITY_POSITION(t, TRUE);
                g_frozen.push_back(t);
                util::toast("Frozen");
            }
        } else {
            if (std::find(g_frozen.begin(), g_frozen.end(), t) != g_frozen.end()) return;  // frozen: it can't fly
            if (ENTITY::IS_ENTITY_A_PED(t)) PED::SET_PED_CAN_RAGDOLL(t, TRUE);
            ENTITY::SET_ENTITY_VELOCITY(t, game::vec(0.f, 0.f, 30.f));
        }
        break;
    }
    default: break;
    }
}

void gunTick(double now, const Ped& p) {
    if (g_gun != kFreeze && !g_frozen.empty()) unfreezeAll();  // the Freeze Gun went off: everything moves again
    if (g_gun == kOff) { g_wasShooting = false; return; }
    const bool shooting = PED::IS_PED_SHOOTING(p) != FALSE;
    if (shooting && now >= g_gunNext) onShot(now);
    g_wasShooting = shooting;
}

void removeCannonCars() {
    for (Vehicle& v : g_cannonCars)
        if (game::exists(v) && !occupied(v)) game::deleteEntity(v);
    g_cannonCars.clear();
}

}  // namespace

void teleportRows(ui::Menu& m) {
    m.action("Teleport to Mission Objective", "Puts you (and your car) at the end of the mission's GPS route, on the ground.",
             [] { toMissionObjective(); }).exp()
        .action("Teleport to Nearest Road", "Puts you (and your car) on the closest road within 300 m.", [] { toNearestRoad(); }).exp()
        .action("Nudge Forward", "Moves you, or the vehicle you're in, Nudge Distance ahead at the same height: to get unstuck. "
                "Undo Last Teleport puts you back.", [] { nudge(false); }).exp()
        .action("Nudge Up", "Moves you, or the vehicle you're in, Nudge Distance straight up.", [] { nudge(true); }).exp()
        .integer("Nudge Distance", &g_nudge, 1, 100, 1, "%d m", "How far Nudge Forward and Nudge Up move you.")
        .toggle("Auto-Teleport to Waypoint", &g_autoWp, "Each new waypoint you place takes you there at once (on the ground, "
                "your car with you). A waypoint already on the map when you switch it on is left alone.",
                [] { g_wpArm = true; });
}

void weaponRows(ui::Menu& m) {
    m.action("Remove All Weapons", "Takes every weapon you carry away and leaves your hands empty. Press twice to confirm.", [] {
         if (g_removing) return util::notify("Still removing weapons");
         const double t = util::now();
         if (t > g_removeArmed) { g_removeArmed = t + 3.0; return util::notify("Press Remove All Weapons again to confirm"); }
         g_removeArmed = 0;
         g_removing = true;
         if (!jobs::post("Removing weapons", [] { removeAllWeapons(); })) g_removing = false;
     }).exp()
        .action("Clean Weapon in Hand", "Takes the soot, dirt and rust off the weapon in your hands.",
                [] { setWear(0.f, 0.f, 0.f, "Weapon cleaned"); }).exp()
        .toggle("No Weapon Wear", &g_noWear, "Weapons you hold don't get dirty or wear out as you use them.").exp()
        .real("Weapon Soot", &g_soot, 0.f, 1.f, 0.1f, "%.1f", "Sets how sooty the weapon in your hands is (0 clean, 1 black).",
              [] { setWear(g_soot, g_dirt, g_rust, nullptr); }).exp().noSave()
        .real("Weapon Dirt", &g_dirt, 0.f, 1.f, 0.1f, "%.1f", "Sets how dirty the weapon in your hands is (0 clean, 1 filthy).",
              [] { setWear(g_soot, g_dirt, g_rust, nullptr); }).exp().noSave()
        .real("Weapon Rust", &g_rust, 0.f, 1.f, 0.1f, "%.1f", "Sets how rusty the weapon in your hands is (0 none, 1 rusted).",
              [] { setWear(g_soot, g_dirt, g_rust, nullptr); }).exp().noSave();
}

void ammoRows(ui::Menu& m) {
    m.toggle("Infinite Ammo (All Weapons)", &g_infAll, "Every weapon you carry never runs out of ammo, through the game's own "
             "switch (Infinite Ammo above refills only the weapon in your hands).").exp();
}

void gunModeRows(ui::Menu& m) {
    m.list("More Gun Modes", &g_gun, kGunNames, "What your shots do as well: Nuke Rounds (a huge blast and a ring of them, "
           "far from you), Airstrike (five blasts where you aim), Vehicle Cannon (fires a car), Freeze Gun (freezes or frees "
           "what you shoot), Launch Gun (sends it flying up).", [] { if (g_gun != kFreeze) unfreezeAll(); }).exp()
        .toggle("Leave Mission Characters Alone", &g_spareMission, "The Freeze and Launch guns ignore the mission's own "
                "people and vehicles.");
}

void rows(ui::Menu& m) {
    teleportRows(m);
    weaponRows(m);
    ammoRows(m);
    gunModeRows(m);
}

bool autoWaypointOn() { return g_autoWp; }

void tick(double now) {
    const bool any = g_autoWp || g_noWear || g_wearPed.valid() || g_infAll || g_infPed.valid() || g_gun != kOff || !g_frozen.empty();
    if (!any) return;
    const Ped p = game::me();
    if (!p.valid()) return;
    if (g_autoWp) autoWaypoint(now);
    if (g_noWear || g_wearPed.valid()) wearTick(now, p);
    if (g_infAll || g_infPed.valid()) infiniteTick(now, p);
    if (g_gun != kOff || !g_frozen.empty()) gunTick(now, p);
}

void reset() {
    g_autoWp = false;
    g_wpArm = true;
    g_noWear = g_infAll = false;
    g_gun = kOff;
    g_wasShooting = false;
    if (g_wearPed.valid() && game::exists(g_wearPed)) VEHICLE::_0x778A1EDA835E6355(g_wearPed, FALSE);
    g_wearPed = Ped{};
    g_wearWeapon = 0;
    if (g_infPed.valid() && game::exists(g_infPed)) WEAPON::_0xB97496400434A90C(g_infPed, FALSE);
    g_infPed = Ped{};
    unfreezeAll();
    removeCannonCars();
}

}  // namespace more_tpweap
