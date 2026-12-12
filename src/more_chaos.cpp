// Kerosene - Chaos: a page linked from World (and one row on the Bodyguards page).
//
// The methods (which natives, their arguments, the radii, counts and timings) come from other GTA VI mods, credited per
// feature below and in release/THIRD-PARTY.txt; this C++ is Kerosene's own:
//  * worldsmith by worldsmithh (https://github.com/worldsmithh/WorldSmithTrainerVI, GPL-3.0-or-later): core/src/world.rs
//    (kill_near, nuke, people_pass, chaos_tick) and core/src/people.rs (spawn_enemies).
//  * GotTwoApples (GPL): src/hook.rs, the Fun & Chaos menu (shockwave, black hole, anti-gravity traffic, launch nearby
//    cars and peds, explode nearby vehicles, meteor shower, jump-around, nearby peds surrender).
//  * palmline (GPL): core/src/people.rs combat_tick (guards attack the ped you aim at, no shot needed).
//
// Left alone by everything here: you, your story character while you're another ped, other players, your bodyguards
// and anyone riding with you. A story mission's own people are spared by the kill and the hostile passes: GTA VI says
// "mission entity" of every ambient ped (world.cpp, seen in game 2026-12-06), so the population type (7: mission) tells,
// as World's Clear Area does. Everything runs on the script fiber (tick, menu actions); spawning on the worker fiber.
#include "kerosene.h"
#include "more_chaos.h"

#include <cmath>
#include <cstdlib>

namespace more_chaos {
namespace {

constexpr float kTau = 6.28318531f;

// Natives ViceHook doesn't name (natives.h), by what they do.
constexpr uint64_t kSetPedCombatInfo = 0x65906998C42CE8FFull;       // PED::_0x65906998C42CE8FF (ped, info hash)
constexpr uint64_t kSetPerscharCanBeKilled = 0x74F8B4CEE63F4C87ull; // PED::_0x74F8B4CEE63F4C87 (perschar hash, bool)
constexpr uint64_t kIsPedACop = 0xCC532654BF7AE433ull;              // _UNNAMED::_0xCC532654BF7AE433 (ped)
constexpr uint64_t kPlayerTargetEntity = 0x6637598F5199C222ull;     // PLAYER::GET_PLAYER_TARGET_ENTITY
constexpr uint64_t kMeleeTarget = 0xED6802C6E75C1611ull;            // PED::GET_MELEE_TARGET_FOR_PED

float frand() { return float(std::rand() % 10000) / 10000.0f; }
float dist2d(const Vector3& a, const Vector3& b) { return std::hypot(a.x - b.x, a.y - b.y); }

bool isCop(const Ped& p) { return game::nativeOk(kIsPedACop) && _UNNAMED::_0xCC532654BF7AE433(p) != FALSE; }

// ---- what is around you ---------------------------------------------------------------------------------
// The game's nearby lists are short (about 16 entries), so a wide area is your list, then the lists of a few of the
// peds found in it, then the people in the vehicles found. Every entry is checked to exist and to be within r.
struct Around {
    std::vector<Ped> peds;
    std::vector<Vehicle> vehs;
};

template <typename T>
void addOnce(std::vector<T>& v, const T& e, size_t cap) {
    if (!e.valid() || v.size() >= cap) return;
    for (const T& o : v)
        if (o == e) return;
    v.push_back(e);
}

Around around(const Vector3& c, float r, size_t cap) {
    Around a;
    const Ped me = game::me();
    if (!game::exists(me)) return a;
    const Vehicle mine = game::vehicle();
    auto within = [&](const Entity& e) { return game::exists(e) && game::dist(game::coords(e), c) <= r; };
    auto addPed = [&](const Ped& p) {
        if (p.valid() && p != me && within(p) && !PED::IS_PED_A_PLAYER(p)) addOnce(a.peds, p, cap);
    };
    auto addVeh = [&](const Vehicle& v) {
        if (v.valid() && v != mine && within(v)) addOnce(a.vehs, v, cap);
    };
    for (const Ped& p : game::nearbyPeds(r + game::dist(c, game::coords(me)), int(cap))) addPed(p);
    for (const Vehicle& v : game::nearbyVehicles(r + game::dist(c, game::coords(me)), int(cap))) addVeh(v);
    int hops = r <= 30.f ? 4 : r <= 60.f ? 8 : 14;
    for (size_t i = 0; i < a.peds.size() && hops > 0 && a.peds.size() < cap; ++i, --hops) {
        const Ped src = a.peds[i];
        if (!game::exists(src)) continue;
        for (const Ped& p : game::pedsNear(src, 64)) addPed(p);
        for (const Vehicle& v : game::vehiclesNear(src, 32)) addVeh(v);
    }
    for (const Vehicle& v : a.vehs)
        for (int seat = -1; seat < 3; ++seat) addPed(VEHICLE::GET_PED_IN_VEHICLE_SEAT(v, seat));
    // Nearest first: the caps below take the closest.
    std::sort(a.peds.begin(), a.peds.end(), [&](const Ped& x, const Ped& y) { return game::dist(game::coords(x), c) < game::dist(game::coords(y), c); });
    std::sort(a.vehs.begin(), a.vehs.end(), [&](const Vehicle& x, const Vehicle& y) { return game::dist(game::coords(x), c) < game::dist(game::coords(y), c); });
    return a;
}

bool rides(const Ped& p, const Vehicle& v) {
    if (!p.valid() || !v.valid() || !game::exists(v)) return false;
    for (int seat = -1; seat < 3; ++seat)
        if (Entity(VEHICLE::GET_PED_IN_VEHICLE_SEAT(v, seat)) == p) return true;
    return false;
}

// You, your story character under you, players, your bodyguards, anyone riding with you.
bool yours(const Ped& p, const Vehicle& mine) {
    return p == game::me() || p == game::basePed() || PED::IS_PED_A_PLAYER(p) || bodyguards::isBodyguard(p) || rides(p, mine);
}

// A vehicle with you or one of yours in it.
bool carriesYours(const Vehicle& v, const Vehicle& mine) {
    if (v == mine) return true;
    for (int seat = -1; seat < 3; ++seat) {
        const Ped occ = VEHICLE::GET_PED_IN_VEHICLE_SEAT(v, seat);
        if (occ.valid() && game::exists(occ) && yours(occ, mine)) return true;
    }
    return false;
}

// A story mission's own ped (population type 7), not one Kerosene spawned.
bool missionPed(const Entity& e) { return !game::spawnedByKerosene(e) && ENTITY::GET_ENTITY_POPULATION_TYPE(e) == 7u; }

bool livePed(const Ped& p) { return game::exists(p) && !PED::IS_PED_DEAD_OR_DYING(p, TRUE); }

// Peds within r of c that aren't yours: alive, at most `max`. onFoot: not sitting in a vehicle.
std::vector<Ped> victims(const Vector3& c, float r, size_t max, bool onFoot, bool humans, bool spareMission) {
    std::vector<Ped> out;
    const Vehicle mine = game::vehicle();
    for (const Ped& p : around(c, r, 96).peds) {
        if (out.size() >= max) break;
        if (!livePed(p) || yours(p, mine)) continue;
        if (onFoot && PED::IS_PED_IN_ANY_VEHICLE(p, FALSE, FALSE, FALSE)) continue;
        if (humans && !PED::IS_PED_HUMAN(p)) continue;
        if (spareMission && missionPed(p)) continue;
        out.push_back(p);
    }
    return out;
}

std::vector<Vehicle> cars(const Vector3& c, float r, size_t max) {
    std::vector<Vehicle> out;
    const Vehicle mine = game::vehicle();
    for (const Vehicle& v : around(c, r, 96).vehs) {
        if (out.size() >= max) break;
        if (!carriesYours(v, mine)) out.push_back(v);
    }
    return out;
}

Vector3 myPos() { return game::coords(game::me()); }

// ---- Area destruction ------------------------------------------------------------------------------------
// method: worldsmith by worldsmithh, world.rs kill_near: up to 40 people within 50 m, health 0 (SET_ENTITY_HEALTH with
// no culprit), skipping the dead, players, guards and a mission's own people.
void killNear() {
    const Ped me = game::me();
    if (!game::exists(me)) return;
    int n = 0;
    for (const Ped& p : victims(myPos(), 50.f, 40, false, false, true)) {
        ENTITY::SET_ENTITY_HEALTH(p, 0, Entity{}, TRUE, TRUE);
        ++n;
    }
    util::log("chaos: killed %d within 50 m", n);
    util::notify(n ? "%d people down within 50 m" : "Nobody to take down within 50 m", n);
}

// method: worldsmith by worldsmithh, world.rs nuke: the ground at the waypoint (at least 150 m away), explosion type 55
// at scale 10 in the centre and at 8 points 15 m around it.
void nukeWaypoint() {
    if (more_tpweap::autoWaypointOn())
        return util::notify("Turn off Auto-Teleport to Waypoint first: it takes you to every waypoint you place");
    if (!HUD::IS_WAYPOINT_ACTIVE()) return util::notify("Set a waypoint on the map first");
    Vector3 at = MAP::_GET_WAYPOINT_COORDS();
    const Vector3 here = myPos();
    const float d = dist2d(at, here);
    if (d < 150.f) return util::notify("The waypoint is only %.0f m away (at least 150 m)", d);
    float z = 0;
    at.z = game::groundZ(at, &z) ? z : here.z;
    for (int k = -1; k < 8; ++k) {
        Vector3 p = at;
        if (k >= 0) { p.x += 15.f * std::cos(k * kTau / 8.f); p.y += 15.f * std::sin(k * kTau / 8.f); }
        FIRE::ADD_EXPLOSION(p, 55, 10.0f, TRUE, FALSE, 1.0f);
    }
    util::log("chaos: nuked %.0f, %.0f (%.0f m away)", at.x, at.y, d);
    util::notify("Boom at the waypoint, %.0f m away", d);
}

// method: GotTwoApples, hook.rs apply_explode_nearby_vehicles: explosion type 4 half a metre above each of up to 10
// vehicles within 65 m (not yours).
void explodeCars() {
    int n = 0;
    for (const Vehicle& v : cars(myPos(), 65.f, 10)) {
        Vector3 p = game::coords(v);
        p.z += 0.5f;
        FIRE::ADD_EXPLOSION(p, 4, 1.0f, TRUE, FALSE, 0.5f);
        ++n;
    }
    util::notify(n ? "%d vehicles blown up" : "No vehicles nearby", n);
}

// method: GotTwoApples, hook.rs step_meteor_shower: every 22 frames, an explosion at a random angle 14-50 m from you,
// 10 m up one time in four (an airburst), else on the ground; its type one of 4, 5, 18, 29, 0.
bool g_meteors = false;
double g_nextMeteor = 0;
void meteor() {
    static const int kTags[5] = {4, 5, 18, 29, 0};
    Vector3 p = myPos();
    const float a = frand() * kTau, d = 14.f + frand() * 36.f;
    p.x += std::cos(a) * d;
    p.y += std::sin(a) * d;
    p.z += std::rand() % 4 == 0 ? 10.f : 0.4f;
    FIRE::ADD_EXPLOSION(p, kTags[std::rand() % 5], 1.0f, TRUE, FALSE, 0.5f);
}

// ---- Physics --------------------------------------------------------------------------------------------
// method: GotTwoApples, hook.rs apply_force_push_shockwave: up to 16 vehicles and 16 peds within 40 m pushed straight
// away from you at s = 30 m/s (8-60), and up at s * 0.45 (SET_ENTITY_VELOCITY).
void shockwave() {
    const Vector3 c = myPos();
    const float s = 30.f;
    int n = 0;
    auto push = [&](const Entity& e) {
        const Vector3 q = game::coords(e);
        const float dx = q.x - c.x, dy = q.y - c.y, d = std::max(0.5f, std::hypot(dx, dy));
        ENTITY::SET_ENTITY_VELOCITY(e, game::vec(dx / d * s, dy / d * s, s * 0.45f));
        ++n;
    };
    for (const Vehicle& v : cars(c, 40.f, 16)) push(v);
    for (const Ped& p : victims(c, 40.f, 16, true, false, false)) push(p);
    util::notify(n ? "Shockwave: %d sent flying" : "Nothing nearby to push", n);
}

// method: GotTwoApples, hook.rs apply_launch_nearby_vehicles: up to 16 vehicles within 55 m, straight up at 18 m/s.
void launchCars() {
    int n = 0;
    for (const Vehicle& v : cars(myPos(), 55.f, 16)) { ENTITY::SET_ENTITY_VELOCITY(v, game::vec(0, 0, 18.f)); ++n; }
    util::notify(n ? "%d vehicles launched" : "No vehicles nearby", n);
}

// method: GotTwoApples, hook.rs apply_launch_nearby_peds: up to 12 peds within 45 m, straight up at 14 m/s.
void launchPeds() {
    int n = 0;
    for (const Ped& p : victims(myPos(), 45.f, 12, true, false, false)) { ENTITY::SET_ENTITY_VELOCITY(p, game::vec(0, 0, 14.f)); ++n; }
    util::notify(n ? "%d people launched" : "Nobody nearby on foot", n);
}

// method: GotTwoApples, hook.rs step_black_hole_vortex: every 2 frames, a centre 18 m ahead of you and 5 m up; up to
// 10 vehicles and 10 peds within 55 m of it pulled in at 18 m/s and swirled around it at 6 + 2 sin(frame * 0.15) m/s,
// 14 m/s towards its height. The lists are found again every half second.
bool g_blackHole = false;
double g_nextHoleScan = 0, g_nextHole = 0;
int g_holeFrame = 0;
std::vector<Entity> g_holeList;
Vector3 holeCentre() {
    const Ped me = game::me();
    Vector3 c = game::coords(me);
    const Vector3 f = ENTITY::GET_ENTITY_FORWARD_VECTOR(me);
    const float len = std::max(0.001f, std::hypot(f.x, f.y));
    c.x += f.x / len * 18.f;
    c.y += f.y / len * 18.f;
    c.z += 5.f;
    return c;
}
void blackHole(double now) {
    const Vector3 c = holeCentre();
    if (now >= g_nextHoleScan) {
        g_nextHoleScan = now + 0.5;
        g_holeList.clear();
        for (const Vehicle& v : cars(c, 55.f, 10)) g_holeList.push_back(v);
        for (const Ped& p : victims(c, 55.f, 10, true, false, false)) g_holeList.push_back(p);
    }
    if (now < g_nextHole) return;
    g_nextHole = now + 1.0 / 30.0;
    const float spin = 6.f + 2.f * std::sin(float(++g_holeFrame) * 0.3f);  // frame * 0.15 at 60 fps, every 2 frames
    const Vehicle mine = game::vehicle();
    for (const Entity& e : g_holeList) {
        if (!game::exists(e) || e == mine) continue;  // the list is up to half a second old: you may have got in since
        const Vector3 q = game::coords(e);
        const float dx = c.x - q.x, dy = c.y - q.y, dz = c.z - q.z;
        const float d = std::max(0.8f, std::sqrt(dx * dx + dy * dy + dz * dz));
        ENTITY::SET_ENTITY_VELOCITY(e, game::vec(dx / d * 18.f - dy / d * spin, dy / d * 18.f + dx / d * spin, dz / d * 14.f));
    }
}

// method: GotTwoApples, hook.rs step_anti_grav_traffic: every 4 frames, up to 12 vehicles within 75 m drift up at
// 3.8 m/s. Found again every half second.
bool g_antiGrav = false;
double g_nextGravScan = 0, g_nextGrav = 0;
std::vector<Vehicle> g_gravList;
void antiGrav(double now) {
    if (now >= g_nextGravScan) {
        g_nextGravScan = now + 0.5;
        g_gravList = cars(myPos(), 75.f, 12);
    }
    if (now < g_nextGrav) return;
    g_nextGrav = now + 4.0 / 60.0;
    const Vehicle mine = game::vehicle();
    for (const Vehicle& v : g_gravList)
        if (v != mine && game::exists(v)) ENTITY::SET_ENTITY_VELOCITY(v, game::vec(0, 0, 3.8f));
}

// method: GotTwoApples, hook.rs step_jump_around: every 30 frames the vehicle you're in is lifted 0.45 m and given
// 5.5 m/s straight up.
bool g_jump = false;
double g_nextJump = 0;
void jumpAround(double now) {
    if (now < g_nextJump) return;
    g_nextJump = now + 0.5;
    const Vehicle v = game::vehicle();
    if (!v.valid() || !game::exists(v)) return;
    // Freeze In Place, Hold Brake or the Flying Car holds it (the lift moves even a frozen car, and the brake kills the
    // fall: it climbed 0.45 m a hop for ever), or Noclip flies it: left alone.
    if (more_vehicle::holding(v) || noclip::active()) return;
    Vector3 p = game::coords(v);
    p.z += 0.45f;
    ENTITY::SET_ENTITY_COORDS_NO_OFFSET(v, p, FALSE, FALSE, FALSE, -1.0f);
    ENTITY::SET_ENTITY_VELOCITY(v, game::vec(0, 0, 5.5f));
}

// ---- Nearby peds surrender ----------------------------------------------------------------------------------
// method: GotTwoApples, hook.rs apply_make_nearby_peds_surrender: up to 16 peds within 45 m put their hands up facing
// you for 15 s (TASK_HANDS_UP, the call NPC Inspector's Hands Up makes for one ped).
void surrender() {
    const Ped me = game::me();
    int n = 0;
    for (const Ped& p : victims(myPos(), 45.f, 16, true, true, false)) {
        TASK::TASK_HANDS_UP(p, 15000, me, -1, 0);
        ++n;
    }
    util::notify(n ? "%d people put their hands up" : "Nobody nearby on foot", n);
}

// ---- Hostile and armed NPCs ----------------------------------------------------------------------------------
// method: worldsmith by worldsmithh, world.rs people_pass. Every 2 s, humans near you (not players, guards or a
// mission's own people), up to 12 a pass. Hostile (60 m, up to 40 at a time): the lo_criminal loadout, the player-enemy
// relationship group, events blocked, no fleeing, combat ability 2, the "aggressive" combat info, you registered as
// their target, a combat task on you kept, their best weapon in hand. Armed (45 m): one of six of the game's loadouts.
// Off: tasks cleared, events unblocked, their own group back, and the ammo taken from everyone but police.
struct Hostile { Ped ped; uint32_t group = 0; };
std::vector<Hostile> g_hostiles;  // Hostile NPCs
std::vector<Hostile> g_enemies;   // Spawn Enemies
std::vector<Ped> g_armed;
bool g_hostile = false, g_weapons = false;
double g_nextPeople = 0;
const char* const kLoadouts[6] = {"lo_criminal", "lo_mission_default_pistol", "lo_security_guard", "lo_swat",
                                  "lo_police_officer", "lo_mission_default_assault"};

void giveLoadout(const Ped& p, const char* name) { WEAPON::_GIVE_WEAPON_COLLECTION_TO_PED(p, util::joaat(name), util::joaat("loadout")); }

void makeHostile(const Ped& p, const Ped& me) {
    giveLoadout(p, "lo_criminal");
    PED::SET_PED_RELATIONSHIP_GROUP_HASH(p, util::joaat("rel_player_enemy"));
    PED::SET_BLOCKING_OF_NON_TEMPORARY_EVENTS(p, TRUE);
    PED::SET_PED_FLEE_ATTRIBUTES(p, 0, FALSE);
    PED::SET_PED_COMBAT_ABILITY(p, 2);
    if (game::nativeOk(kSetPedCombatInfo)) PED::_0x65906998C42CE8FF(p, util::joaat("aggressive"));
    PED::REGISTER_TARGET(p, me, TRUE);
    TASK::TASK_COMBAT_PED(p, me, 0, 0, -1, 0);
    PED::SET_PED_KEEP_TASK(p, TRUE);
    const Hash w = WEAPON::GET_BEST_PED_WEAPON(p, FALSE, TRUE);
    if (w) WEAPON::SET_CURRENT_PED_WEAPON(p, w, TRUE, 0, FALSE, FALSE, 4);
}

void calm(std::vector<Hostile>& list) {
    for (const Hostile& h : list) {
        if (!game::exists(h.ped)) continue;
        TASK::CLEAR_PED_TASKS(h.ped, TRUE, FALSE);
        PED::SET_PED_KEEP_TASK(h.ped, FALSE);
        PED::SET_BLOCKING_OF_NON_TEMPORARY_EVENTS(h.ped, FALSE);
        if (h.group) PED::SET_PED_RELATIONSHIP_GROUP_HASH(h.ped, h.group);
        if (!isCop(h.ped)) WEAPON::_REMOVE_ALL_PED_AMMO(h.ped);
    }
    list.clear();
}

void disarm() {
    for (const Ped& p : g_armed)
        if (game::exists(p) && !isCop(p)) WEAPON::_REMOVE_ALL_PED_AMMO(p);
    g_armed.clear();
}

bool listed(const std::vector<Hostile>& v, const Ped& p) {
    for (const Hostile& h : v) if (h.ped == p) return true;
    return false;
}
bool listed(const std::vector<Ped>& v, const Ped& p) {
    for (const Ped& o : v) if (o == p) return true;
    return false;
}

void peoplePass() {
    const Ped me = game::me();
    if (!livePed(me)) return;
    auto gone = [](const Ped& p) { return !game::exists(p); };
    // The dead don't hold one of the 40 places (they need no calming either), so more come as they fall.
    g_hostiles.erase(std::remove_if(g_hostiles.begin(), g_hostiles.end(), [](const Hostile& h) { return !livePed(h.ped); }), g_hostiles.end());
    g_enemies.erase(std::remove_if(g_enemies.begin(), g_enemies.end(), [&](const Hostile& h) { return gone(h.ped); }), g_enemies.end());
    g_armed.erase(std::remove_if(g_armed.begin(), g_armed.end(), gone), g_armed.end());
    const size_t room = g_hostile ? std::min<size_t>(12, g_hostiles.size() >= 40 ? 0 : 40 - g_hostiles.size()) : 0;
    const Vector3 c = myPos();
    size_t madeH = 0, madeW = 0;
    for (const Ped& p : victims(c, g_hostile ? 60.f : 45.f, 40, false, true, true)) {
        if (madeH >= room && (!g_weapons || madeW >= 12)) break;
        if (listed(g_enemies, p)) continue;
        const float d = game::dist(game::coords(p), c);
        const bool hostileAlready = listed(g_hostiles, p);
        if (g_hostile && d < 60.f && madeH < room && !hostileAlready) {
            g_hostiles.push_back({p, PED::GET_PED_RELATIONSHIP_GROUP_HASH(p)});
            makeHostile(p, me);
            // Random NPC Weapons switched off later mustn't take a fighting ped's ammo (Hostile's own off does that).
            g_armed.erase(std::remove(g_armed.begin(), g_armed.end(), p), g_armed.end());
            ++madeH;
        } else if (g_weapons && d < 45.f && madeW < 12 && !hostileAlready && !listed(g_armed, p)) {
            giveLoadout(p, kLoadouts[std::rand() % 6]);
            g_armed.push_back(p);
            ++madeW;
        }
    }
    if (g_armed.size() > 300) g_armed.erase(g_armed.begin(), g_armed.begin() + long(g_armed.size() - 300));
    if (madeH || madeW) util::log("chaos: %zu more hostile, %zu more armed", madeH, madeW);
}

// ---- Anyone can die ------------------------------------------------------------------------------------------
// method: worldsmith by worldsmithh, world.rs chaos_tick: every 2 s, the story characters among the humans within
// 100 m are made killable (their persistent-character hash, SET_PERSCHAR_CAN_BE_KILLED true); off: each one made
// protected again.
bool g_anyoneDies = false;
std::vector<uint32_t> g_killable;
double g_nextDie = 0;
void killablePass() {
    if (!game::nativeOk(kSetPerscharCanBeKilled)) return;
    const Vehicle mine = game::vehicle();
    int n = 0;
    for (const Ped& p : around(myPos(), 100.f, 64).peds) {
        if (!livePed(p) || yours(p, mine) || !PED::IS_PED_HUMAN(p)) continue;
        const Entity pc = PERSCHAR::_GET_PERSCHAR_INDEX_FROM_PED_INDEX(p);
        if (!pc.valid()) continue;
        const uint32_t h = uint32_t(PERSCHAR::VI_GET_PERSCHAR_CHARACTER_HASH(pc));
        if (!h) continue;
        bool known = false;
        for (uint32_t k : g_killable) known = known || k == h;
        if (known) continue;
        PED::_0x74F8B4CEE63F4C87(h, TRUE);
        g_killable.push_back(h);
        ++n;
    }
    if (n) util::log("chaos: %d more story characters killable", n);
}
void protectAgain() {
    if (g_killable.empty()) return;
    for (uint32_t h : g_killable) PED::_0x74F8B4CEE63F4C87(h, FALSE);
    util::log("chaos: %zu story characters protected again", g_killable.size());
    g_killable.clear();
}

// ---- Spawn enemies -------------------------------------------------------------------------------------------
// method: worldsmith by worldsmithh, people.rs spawn_enemies: N armed hostiles spread on a ring 50 m (+-4) around you,
// on the ground, facing you; if the first one is police (who won't attack), someone's model from around you instead.
// Each gets a loadout and the hostile setup above, its combat task on you given on the fiber that made it.
int g_enemyCount = 1, g_enemyType = 0;
unsigned g_resetCount = 0;  // reset() while a Spawn Enemies job runs stops it (Turn Everything Off calmed the rest)
const int kEnemyCounts[3] = {1, 10, 20};
const char* const kEnemyModels[3] = {nullptr, "g_m_m_guardia_00", "cs_the_hitman"};  // People Around You, Guardia, Hitman

uint64_t localModel() {
    std::vector<uint64_t> keys;
    const uint64_t mine = game::modelOf(game::me());
    for (const Ped& p : game::nearbyPeds(100.f, 32)) {
        if (!livePed(p) || !PED::IS_PED_HUMAN(p) || isCop(p) || bodyguards::isBodyguard(p)) continue;
        const uint64_t k = game::modelOf(p);
        if (k && k != mine && std::find(keys.begin(), keys.end(), k) == keys.end()) keys.push_back(k);
    }
    return keys.empty() ? 0 : keys[size_t(std::rand()) % keys.size()];
}

void spawnEnemies() {
    const int n = kEnemyCounts[g_enemyCount % 3];
    const int type = g_enemyType % 3;
    const unsigned gen = g_resetCount;
    jobs::post(n == 1 ? "Spawning an enemy" : "Spawning enemies", [n, type, gen] {
        const Ped me = game::me();
        if (!game::exists(me)) return util::notify("No character to attack");
        uint64_t key = kEnemyModels[type] ? util::modelKey(kEnemyModels[type]) : localModel();
        if (!key) return util::notify("Nobody around to copy: pick another enemy type");
        const Vector3 c = game::coords(me);
        const float turn = frand() * kTau;
        int made = 0;
        bool checked = false;
        for (int i = 0; i < n && g_resetCount == gen; ++i) {
            const float a = turn + float(i) * kTau / float(n), r = 50.f + float(std::rand() % 9) - 4.f;
            Vector3 at = game::vec(c.x + r * std::cos(a), c.y + r * std::sin(a), c.z);
            float z = 0;
            if (game::groundZ(at, &z)) at.z = z + 1.0f;
            const float heading = std::atan2(c.y - at.y, c.x - at.x) - kTau / 4.f;  // facing you
            if (!game::loadModel(key, 6000)) { util::log("chaos: enemy model %016llX didn't load", (unsigned long long)key); break; }
            Ped p;
            const bool ok = game::createPed(key, at, heading, &p);
            game::releaseModel(key);
            if (!ok || !game::exists(p)) continue;
            if (g_resetCount != gen) {  // Turn Everything Off while it was being made
                Entity e = p;
                game::deleteEntity(e);
                break;
            }
            if (!checked) {
                checked = true;
                if (isCop(p)) {  // police won't attack you: copy a local instead
                    Entity e = p;
                    game::deleteEntity(e);
                    key = localModel();
                    if (!key) return util::notify("That model is police (won't attack) and nobody is around to copy");
                    --i;
                    continue;
                }
            }
            giveLoadout(p, kLoadouts[i % 6 == 4 ? 0 : i % 6]);  // no police loadout on an enemy
            g_enemies.push_back({p, PED::GET_PED_RELATIONSHIP_GROUP_HASH(p)});
            makeHostile(p, me);
            ++made;
        }
        util::log("chaos: %d of %d enemies spawned (%016llX)", made, n, (unsigned long long)key);
        if (g_resetCount != gen) return;
        if (!made) return util::notify("Couldn't spawn enemies (ViceHook.log)");
        util::notify(made == 1 ? "An enemy is coming for you, about 50 m away" : "%d enemies are coming for you, about 50 m away", made);
    });
}

// ---- Guards attack what you aim at -----------------------------------------------------------------------------
// method: palmline, people.rs combat_tick (GUARD_AIM): the target is the ped you free-aim at, else your lock-on target
// (GET_PLAYER_TARGET_ENTITY), else your melee target; a live ped that isn't a guard. Aiming alone makes it a foe of
// the squad (bodyguards.cpp scanFoes asks guardAimTarget()), which sends every ready guard after it.
bool g_guardAim = false;
Ped g_aimTarget;
double g_aimSeen = 0;
void trackGuardAim(double now) {
    const Ped me = game::me();
    Entity t = game::aimedEntity();
    if (!(game::isPed(t) && livePed(t))) {
        t = Entity{};
        if (game::nativeOk(kPlayerTargetEntity)) PLAYER::GET_PLAYER_TARGET_ENTITY(game::player(), reinterpret_cast<Any>(&t));
    }
    if (!(game::isPed(t) && livePed(t)) && game::nativeOk(kMeleeTarget)) t = PED::GET_MELEE_TARGET_FOR_PED(me);
    if (!t.valid() || t == me || !game::isPed(t) || !livePed(t) || bodyguards::isBodyguard(t) || PED::IS_PED_A_PLAYER(t)) return;
    g_aimTarget = t;
    g_aimSeen = now;
}

bool anyOn() { return g_meteors || g_blackHole || g_antiGrav || g_jump || g_hostile || g_weapons || g_anyoneDies || g_guardAim; }
}  // namespace

bool guardAimTarget(engine::Handle* out) {
    if (!g_guardAim || !g_aimTarget.valid() || util::now() - g_aimSeen > 0.5) return false;
    *out = toHandle(g_aimTarget);
    return true;
}

void tick(double now) {
    // Switched off since the last frame: give back what each one changed (once).
    if (!g_hostile && !g_hostiles.empty()) calm(g_hostiles);
    if (!g_weapons && !g_armed.empty()) disarm();
    if (!g_anyoneDies && !g_killable.empty()) protectAgain();
    if (!g_blackHole && !g_holeList.empty()) g_holeList.clear();
    if (!g_antiGrav && !g_gravList.empty()) g_gravList.clear();
    if (!anyOn()) return;
    const Ped me = game::me();
    if (!game::exists(me)) return;

    if (g_guardAim) trackGuardAim(now);
    if (g_meteors && now >= g_nextMeteor) { g_nextMeteor = now + 22.0 / 60.0; meteor(); }
    if (g_blackHole) blackHole(now);
    if (g_antiGrav) antiGrav(now);
    if (g_jump) jumpAround(now);
    if ((g_hostile || g_weapons) && now >= g_nextPeople) { g_nextPeople = now + 2.0; peoplePass(); }
    if (g_anyoneDies && now >= g_nextDie) { g_nextDie = now + 2.0; killablePass(); }
}

void reset() {
    ++g_resetCount;
    g_meteors = g_blackHole = g_antiGrav = g_jump = g_hostile = g_weapons = g_anyoneDies = g_guardAim = false;
    calm(g_hostiles);
    calm(g_enemies);
    disarm();
    protectAgain();
    g_holeList.clear();
    g_gravList.clear();
    g_aimTarget = Ped{};
}

void guardRows(ui::Menu& m) {
    m.toggle("Attack What You Aim At", &g_guardAim,
             "Your guards go for the person you aim at (or lock on to, or square up to) without you firing a shot.").exp();
}

void rows(ui::Menu& m) {
    static int page = -1;
    if (page < 0) {
        page = ui::create("Chaos", "chaos");
        ui::get(page)
            // ---- destruction ----
            .action("Kill Everyone Nearby", "Everyone within 50 m drops dead (up to 40). Not you, your bodyguards, anyone riding "
                    "with you or a story mission's own people.", [] { killNear(); }).exp()
            .action("Nuke the Waypoint", "A huge blast at the waypoint on the map and a ring of blasts around it. The waypoint "
                    "has to be at least 150 m away.", [] { nukeWaypoint(); }).exp()
            .action("Explode Nearby Vehicles", "Blows up up to 10 vehicles within 65 m. Not the one you're in, nor one your "
                    "bodyguards ride in.", [] { explodeCars(); })
            .toggle("Meteor Shower", &g_meteors, "Explosions rain down around you, 14 to 50 m away, a few of them in the air.")
            .noSave()
            // ---- physics ----
            .action("Shockwave", "Throws every vehicle and person within 40 m away from you and into the air.", [] { shockwave(); })
            .action("Launch Nearby Vehicles", "Sends up to 16 vehicles within 55 m flying straight up.", [] { launchCars(); })
            .action("Launch Nearby Peds", "Sends up to 12 people on foot within 45 m flying straight up.", [] { launchPeds(); })
            .toggle("Black Hole", &g_blackHole, "A vortex 18 m in front of you pulls in the vehicles and people around it and "
                    "spins them. Off: they drop.")
            .noSave()
            .toggle("Anti-Gravity Traffic", &g_antiGrav, "The vehicles within 75 m float up into the sky. Off: they fall back down.")
            .noSave()
            .toggle("Jump Around", &g_jump, "The vehicle you're in hops into the air twice a second.")
            .noSave()
            // ---- people ----
            .action("Nearby Peds Surrender", "Up to 16 people on foot within 45 m put their hands up, facing you, for 15 seconds.",
                    [] { surrender(); })
            .toggle("Hostile NPCs", &g_hostile, "The people within 60 m arm themselves and attack you (up to 40 at a time, more as "
                    "you move). Off: they calm down, go back to their own side and lose their ammo.")
            .exp()
            .noSave()
            .toggle("Random NPC Weapons", &g_weapons, "The people within 45 m are handed one of the game's weapon loadouts at "
                    "random. Off: their ammo is taken back (not from police).")
            .exp()
            .noSave()
            .toggle("Anyone Can Die", &g_anyoneDies, "Story characters near you can be killed. Off: they're protected again. "
                    "Killing one may break a mission.")
            .exp()
            .noSave()
            .list("Enemy Count", &g_enemyCount, {"1", "10", "20"}, "How many Spawn Enemies sends.")
            .list("Enemy Type", &g_enemyType, {"People Around You", "Guardia", "Hitman"},
                  "Who comes: a copy of someone near you, Guardia gang members, or hitmen.")
            .action("Spawn Enemies", "Armed enemies appear on a ring about 50 m around you and come for you. Turn Everything "
                    "Off calms the ones still alive.", [] { spawnEnemies(); })
            .exp();
    }
    m.link("Chaos", page, "Kill everyone nearby, nuke the waypoint, meteors, a black hole, shockwaves, anti-gravity traffic, "
           "hostile NPCs, enemies, story characters who can die.");
}

}  // namespace more_chaos
