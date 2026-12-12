// Kerosene - more vehicle options: Vehicle Controls (engine, headlights, doors, hazard lights, keep the engine running,
// neon, siren, opacity), Get Into / Bring the Nearest Vehicle, Flip And Settle, Freeze In Place, Flying Car (Vehicle page),
// Cruise Control, Hold Brake, Launch (Performance), No Dents or Fires (Protection & Repair), Spawn Aircraft In The Air and
// Spawned Cars Alarm Off (Vehicle Spawner).
//
// The methods (which natives, their arguments and order) follow worldsmith by worldsmithh
// (https://github.com/worldsmithh/WorldSmithTrainerVI, GPL-3.0-or-later), palmline, VImenu and GotTwoApples, as named at
// each feature; this C++ is Kerosene's own. None of these rows was confirmed in game by the source mods (EXP), except
// GotTwoApples' neon and opacity.
//
// Held options (hazards, headlights, neon, keep engine running, no dents, opacity) follow the vehicle you're in: they go
// on the one you get into and come off the one you were in before; switched off, they come off the last one.
#include "kerosene.h"
#include "more_vehicle.h"

#include <algorithm>
#include <cmath>

namespace more_vehicle {
namespace {

bool b8(BOOL x) { return (x & 0xFF) != 0; }
bool alive(const Entity& e) { return e.valid() && game::exists(e); }
Vehicle needCar() {
    const Vehicle v = game::vehicle();
    if (!v.valid()) util::notify("Get in a vehicle first");
    return v;
}

// An option held on the vehicle you're in: put on the one you get into, taken off the one before, re-sent every second
// (the game turns some of these off by itself), taken off the last one when switched off.
using SetFn = void (*)(const Vehicle& v, bool on);
struct Hold {
    Vehicle v;
    void step(bool on, const Vehicle& cur, bool slow, SetFn set) {
        if (!on || !cur.valid()) return;
        if (cur != v) {
            if (alive(v)) set(v, false);
            v = cur;
            set(v, true);
        } else if (slow) {
            set(v, true);
        }
    }
    void now(const Vehicle& cur, SetFn set) {  // the option just changed: the vehicle you're in now, else the one held
        const Vehicle target = cur.valid() ? cur : v;
        if (v.valid() && v != target && alive(v)) set(v, false);
        v = target;
        if (alive(v)) set(v, true);
    }
    void off(SetFn set) {
        if (alive(v)) set(v, false);
        v = Vehicle{};
    }
};

// ---- Engine on / off. method: worldsmith by worldsmithh, car.rs (engine) ------------------------------------------------
void engineToggle() {
    const Vehicle v = needCar();
    if (!v.valid()) return;
    const bool on = b8(_UNNAMED::_0xD33613CFE552CF8A(v));  // IS_VEHICLE_ENGINE_ON
    VEHICLE::SET_VEHICLE_ENGINE_ON(v, on ? FALSE : TRUE, TRUE, on ? TRUE : FALSE);
    util::notify(on ? "Engine off" : "Engine on");
}

// ---- Headlights: game / always on / always off. method: worldsmith, car.rs (lights) ------------------------------------
int g_lights = 0;
constexpr int kLightMode[3] = {0, 2, 1};  // SET_VEHICLE_LIGHTS: 0 the game decides, 2 on, 1 off
Hold g_lightsHold;
void setLights(const Vehicle& v, bool on) { VEHICLE::SET_VEHICLE_LIGHTS(v, on ? kLightMode[g_lights % 3] : 0); }

// ---- Doors: open all or shut all, break one off. method: worldsmith, car.rs (doors); GotTwoApples hook.rs (break) -------
void doorsToggle() {
    const Vehicle v = needCar();
    if (!v.valid()) return;
    bool open = false;
    for (int d = 0; d < 6 && !open; ++d) open = VEHICLE::_0x098A5D55219FEBD4(v, d) > 0.1f;  // GET_VEHICLE_DOOR_ANGLE_RATIO
    if (open) {
        VEHICLE::SET_VEHICLE_DOORS_SHUT(v, FALSE);
        util::notify("Doors shut");
    } else {
        for (int d = 0; d < 6; ++d) VEHICLE::SET_VEHICLE_DOOR_OPEN(v, d, FALSE, FALSE);
        util::notify("Doors open");
    }
}
int g_breakDoor = 0;
void breakDoor() {
    const Vehicle v = needCar();
    if (!v.valid()) return;
    VEHICLE::SET_VEHICLE_DOOR_BROKEN(v, g_breakDoor % 6, FALSE);  // FALSE: it falls off (not deleted)
    util::notify("Door broken off");
}

// ---- Hazard lights. method: worldsmith, car.rs (hazards) ---------------------------------------------------------------
bool g_hazards = false;
Hold g_hazardsHold;
void setHazards(const Vehicle& v, bool on) {
    for (int side = 0; side < 2; ++side) VEHICLE::SET_VEHICLE_INDICATOR_LIGHTS(v, side, on ? TRUE : FALSE);
}

// ---- Keep the engine running when you get out. method: menyoo-dx12's row, by the ViceHook native (untested there) -------
bool g_keepEngine = false;
Hold g_keepHold;
void setKeepEngine(const Vehicle& v, bool on) { VEHICLE::SET_VEHICLE_KEEP_ENGINE_ON_WHEN_ABANDONED(v, on ? TRUE : FALSE); }

// ---- Neon on all four sides. method: worldsmith, custom.rs (neon); GotTwoApples hook.rs (all four sides) ---------------
bool g_neon = false;
Hold g_neonHold;
void setNeon(const Vehicle& v, bool on) {
    const BOOL b = on ? TRUE : FALSE;
    VEHICLE::_0x10BB3CFC3250A9D5(v, b, b, b, b);  // SET_VEHICLE_NEON_SIDES: left, right, front, back
}

// ---- Siren on / off. method: worldsmith, vehicle.rs (sirens): the state is read back 0.4 s later --------------------------
Vehicle g_sirenV;
bool g_sirenWant = false;
double g_sirenCheck = 0;
void sirenToggle() {
    const Vehicle v = needCar();
    if (!v.valid()) return;
    const bool on = b8(VEHICLE::IS_VEHICLE_SIREN_ON(v));
    VEHICLE::_0xBF8DB1700AE93DC1(v, on ? FALSE : TRUE);    // SET_VEHICLE_SIREN
    VEHICLE::_0x23E82748BCEE97B8(v, on ? 0 : 1, 0, 0);     // the emergency siren state
    g_sirenV = v;
    g_sirenWant = !on;
    g_sirenCheck = util::now() + 0.4;
}
void sirenCheck(double now) {
    if (g_sirenCheck == 0 || now < g_sirenCheck) return;
    g_sirenCheck = 0;
    if (!alive(g_sirenV)) return;
    const bool on = b8(VEHICLE::IS_VEHICLE_SIREN_ON(g_sirenV));
    if (on == g_sirenWant) util::notify(on ? "Siren on" : "Siren off");
    else if (g_sirenWant) util::notify("The siren didn't come on: this vehicle may have no siren (Police Siren adds one)");
    else util::notify("The siren is still on");
}

// ---- Opacity: see-through or invisible. method: palmline toggles.rs and GotTwoApples hook.rs (alpha); worldsmith
// toggles.rs (not drawn) -----------------------------------------------------------------------------------------------------
int g_opacity = 0;  // 0 solid, 1-4 80/60/40/20 %, 5 invisible
constexpr int kAlpha[5] = {255, 204, 153, 102, 51};
Hold g_opacityHold;
void setOpacity(const Vehicle& v, bool on) {
    if (!on || g_opacity <= 0) {
        ENTITY::RESET_ENTITY_ALPHA(v);
        ENTITY::SET_ENTITY_VISIBLE(v, TRUE);
    } else if (g_opacity >= 5) {
        ENTITY::SET_ENTITY_VISIBLE(v, FALSE);
    } else {
        ENTITY::SET_ENTITY_VISIBLE(v, TRUE);
        ENTITY::SET_ENTITY_ALPHA(v, kAlpha[g_opacity], FALSE);
    }
}

// ---- No dents or fires. method: worldsmith, vehicle.rs (protect, toggle_dents) -----------------------------------------
bool g_noDents = false;
Hold g_dentsHold;
void setNoDents(const Vehicle& v, bool on) {
    const BOOL b = on ? TRUE : FALSE;
    VEHICLE::SET_VEHICLE_STRONG(v, b);
    VEHICLE::SET_VEHICLE_CAN_BE_VISIBLY_DAMAGED(v, on ? FALSE : TRUE);
    VEHICLE::SET_VEHICLE_HAS_UNBREAKABLE_LIGHTS(v, b);
    VEHICLE::SET_DISABLE_VEHICLE_ENGINE_FIRES(v, b);
    VEHICLE::SET_DISABLE_VEHICLE_PETROL_TANK_FIRES(v, b);
}

// ---- Freeze in place. method: palmline, toggles.rs (freeze_car): the car you're in, or the one already held --------------
bool g_freeze = false;
Vehicle g_frozen;
void freezeStep(const Vehicle& cur) {
    const Vehicle want = cur.valid() ? cur : g_frozen;
    if (g_frozen.valid() && g_frozen != want && alive(g_frozen)) ENTITY::FREEZE_ENTITY_POSITION(g_frozen, FALSE);
    g_frozen = want;
    if (alive(want)) ENTITY::FREEZE_ENTITY_POSITION(want, TRUE);
}
void freezeOff() {
    // Noclip holds the vehicle you're in frozen itself (and releases it when it ends): not unfrozen under it.
    const bool noclipHas = noclip::active() && g_frozen == game::vehicle();
    if (alive(g_frozen) && !noclipHas) ENTITY::FREEZE_ENTITY_POSITION(g_frozen, FALSE);
    g_frozen = Vehicle{};
}

// ---- Get into the nearest vehicle / bring the nearest vehicle. method: worldsmith, vehicle.rs (get_in), menu.rs
// (bring_nearest_vehicle) ------------------------------------------------------------------------------------------------
Vehicle nearest(float minDist, float maxDist) {
    const Vector3 at = game::coords(game::me());
    Vehicle best;
    float bestD = maxDist;
    for (const Vehicle& v : game::nearbyVehicles(maxDist, 32)) {
        const float d = game::dist(game::coords(v), at);
        if (d >= minDist && d <= bestD) { bestD = d; best = v; }
    }
    return best;
}
void getInNearest() {
    if (game::vehicle().valid()) return util::notify("You're in a vehicle already");
    const Vehicle v = nearest(0.f, 30.f);
    if (!v.valid()) return util::notify("No vehicle within 30 m");
    if (VEHICLE::GET_PED_IN_VEHICLE_SEAT(v, -1).valid()) return util::notify("Someone is in the driver's seat of the nearest vehicle");
    PED::SET_PED_INTO_VEHICLE(game::me(), v, -1);
    util::notify("In the driver's seat");
}
void bringNearest() {
    const Vehicle v = nearest(3.f, 400.f);
    if (!v.valid()) return util::notify("No vehicle between 3 and 400 m");
    const Entity from = game::mover();
    const Vector3 p = game::coords(from);
    const Vector3 ahead = game::offset(from, 0.f, 1.f, 0.f);
    float fx = ahead.x - p.x, fy = ahead.y - p.y;
    const float len = std::sqrt(fx * fx + fy * fy);
    if (len > 0.01f) { fx /= len; fy /= len; } else { fx = 0.f; fy = 1.f; }
    const float reach = from == game::me() ? 4.f : 7.f;  // in a vehicle, past its nose
    game::teleport(v, game::vec(p.x + fx * reach, p.y + fy * reach, p.z + 0.3f));
    ENTITY::SET_ENTITY_VELOCITY(v, game::vec(0.f, 0.f, 0.f));
    util::notify("Brought the nearest vehicle");
}

// ---- Flip and settle. method: VImenu sandbox.cpp and worldsmith toggles.rs: pitch and roll zeroed, then the game's own
// "on the ground properly" (VImenu passes TRUE as the second argument, worldsmith FALSE: the other is tried if one fails) --
void flipAndSettle() {
    const Vehicle v = needCar();
    if (!v.valid()) return;
    const Vector3 r = ENTITY::GET_ENTITY_ROTATION(v, 2);
    ENTITY::SET_ENTITY_ROTATION(v, game::vec(0.f, 0.f, r.z), 2, TRUE);
    bool ok = b8(VEHICLE::SET_VEHICLE_ON_GROUND_PROPERLY(v, TRUE, 0, FALSE));
    if (!ok) ok = b8(VEHICLE::SET_VEHICLE_ON_GROUND_PROPERLY(v, FALSE, 0, FALSE));
    util::notify(ok ? "Back on its wheels" : "Flipped upright (the game couldn't find the ground under it)");
}

// ---- Launch. method: palmline, toggles.rs (launch_velocity): 25 m/s ahead (flat) and 18 m/s up ----------------------------
void launch() {
    const Vehicle v = needCar();
    if (!v.valid()) return;
    const Vector3 p = game::coords(v);
    const Vector3 a = game::offset(v, 0.f, 1.f, 0.f);
    float fx = a.x - p.x, fy = a.y - p.y;
    const float len = std::sqrt(fx * fx + fy * fy);
    if (len > 0.01f) { fx /= len; fy /= len; } else { fx = fy = 0.f; }  // nose straight up: straight up
    ENTITY::SET_ENTITY_VELOCITY(v, game::vec(fx * 25.f, fy * 25.f, 18.f));
}

// ---- Cruise control. method: palmline, toggles.rs (cruise_step) ----------------------------------------------------------
bool g_cruise = false;
float g_cruiseHold = -1.f;
Vehicle g_cruiseV;
void cruiseStop(const char* why) {
    g_cruise = false;
    g_cruiseHold = -1.f;
    g_cruiseV = Vehicle{};
    if (why) util::notify("%s", why);
}
int aircraftKind(uint64_t key);
// A helicopter or plane: kept for the vehicle last asked about (asked every frame while Cruise Control drives).
bool aircraftNow(const Vehicle& v) {
    static Vehicle s_v;
    static bool s_air = false;
    if (v != s_v) { s_v = v; s_air = aircraftKind(game::modelOf(v)) != 0; }
    return s_air;
}
void cruiseStep(const Vehicle& v) {
    if (g_cruiseHold < 0.f && (!v.valid() || !game::driverSeat())) return cruiseStop("Cruise Control: drive a vehicle first");
    if (!v.valid() || !game::driverSeat() || (g_cruiseV.valid() && v != g_cruiseV)) return cruiseStop("Cruise Control off: you left the driver's seat");
    // A car off the ground (Vehicle Jump, Launch, a crest, Anti-Gravity): its speed counts the climb and the fall, which
    // mustn't become the speed held, and a forward push would flatten the arc. Held again once it lands.
    if (ENTITY::IS_ENTITY_IN_AIR(v) && !aircraftNow(v)) return;
    const float speed = ENTITY::GET_ENTITY_SPEED(v);
    if (g_cruiseHold < 0.f) {
        if (speed < 3.f) return cruiseStop("Cruise Control: drive faster first");
        g_cruiseHold = speed;
        g_cruiseV = v;
        util::notify("Cruise Control: holding %.0f km/h", speed * 3.6f);
        return;
    }
    if (speed < 0.6f * g_cruiseHold) return cruiseStop("Cruise Control off: you braked");
    g_cruiseHold = std::max(g_cruiseHold, speed);
    if (speed < g_cruiseHold) VEHICLE::SET_VEHICLE_FORWARD_SPEED(v, g_cruiseHold, FALSE);
}

// ---- Hold brake. method: VImenu, sandbox.cpp: forward speed 0 every frame ----------------------------------------------
bool g_brake = false;

// ---- Flying car. method: worldsmith, flycar.rs: take off fast with the throttle held and pulling back, then a simple
// flight model (pitch eases to a climb angle that shrinks with speed, banking turns, thrust, drag above cruise, gravity
// along the pitch) set as rotation and velocity each frame. GTA VI's entity rotations are radians. -------------------------
bool g_fly = false;
constexpr float kTakeoff = 18.f, kCruise = 65.f, kThrust = 7.f, kBankDeg = 65.f, kClimb = 9.f;
struct Flight { bool on = false; Vehicle v; float speed = 0, yaw = 0, pitch = 0, roll = 0; double at = 0; };
Flight g_flight;
bool g_flyArmed = true;
float axis(SHORT s) {
    const float a = float(s) / 32767.f;
    return std::fabs(a) < 0.2f ? 0.f : std::max(-1.f, std::min(1.f, a));
}
void flyInput(float* throttle, float* brake, float* pull, float* bank) {
    *throttle = *brake = *pull = *bank = 0.f;
    if (ui::isOpen() || ui::textInputActive()) return;
    auto k = [](int vk) { return ui::keyDown(vk) ? 1.f : 0.f; };
    util::Pad pad{};
    const bool havePad = util::padState(&pad);
    *throttle = std::max(k('W'), havePad ? pad.rightTrigger / 255.f : 0.f);
    *brake = std::max(k('S'), havePad ? pad.leftTrigger / 255.f : 0.f);
    *pull = std::max(-1.f, std::min(1.f, k(VK_DOWN) - k(VK_UP) - (havePad ? axis(pad.ly) : 0.f)));
    *bank = std::max(-1.f, std::min(1.f, k(VK_RIGHT) - k(VK_LEFT) + (havePad ? axis(pad.lx) : 0.f)));
}
void flyStep(const Vehicle& v, double now) {
    float throttle, brake, pull, bank;
    flyInput(&throttle, &brake, &pull, &bank);
    if (pull <= 0.1f) g_flyArmed = true;
    if (!v.valid() || !game::driverSeat() || noclip::active()) { g_flight.on = false; return; }
    if (g_flight.on && g_flight.v != v) g_flight.on = false;
    if (!g_flight.on) {
        const float speedNow = ENTITY::GET_ENTITY_SPEED(v);
        if (!(throttle > 0.5f && pull > 0.5f && speedNow >= kTakeoff && g_flyArmed)) return;
        g_flight = Flight{true, v, speedNow, ENTITY::GET_ENTITY_ROTATION(v, 2).z, 0.f, 0.f, now};
        g_flyArmed = false;
        util::log("more_vehicle: flying car took off at %.0f m/s", speedNow);
    }
    Flight& s = g_flight;
    const float dt = std::max(0.001f, std::min(0.1f, float(now - s.at)));
    s.at = now;
    const float ease = std::min(1.f, dt * 3.f);
    const float maxPitch = std::asin(std::max(0.05f, std::min(1.f, kClimb / std::max(1.f, s.speed))));
    const float wantPitch = pull * maxPitch * (pull < 0.f ? 7.f / 6.f : 1.f);  // diving a little steeper than climbing
    s.pitch += (wantPitch - s.pitch) * ease;
    s.roll += (bank * kBankDeg * 0.01745329252f - s.roll) * ease;
    s.yaw -= std::max(-1.5f, std::min(1.5f, 9.81f * std::tan(s.roll) / std::max(5.f, s.speed))) * dt;
    s.speed += kThrust * (throttle - brake) * dt;
    if (s.speed > kCruise) s.speed -= (s.speed - kCruise) * 0.5f * dt;
    s.speed -= 9.81f * std::sin(s.pitch) * dt * 0.5f;
    if (throttle < 0.1f && s.speed < kTakeoff) { s.on = false; return; }  // slow and off the throttle: it's a car again
    s.speed = std::max(0.f, s.speed);
    const float cp = std::cos(s.pitch), sp = std::sin(s.pitch);
    ENTITY::SET_ENTITY_ROTATION(v, game::vec(s.pitch, -s.roll, s.yaw), 2, TRUE);
    ENTITY::SET_ENTITY_VELOCITY(v, game::vec(-std::sin(s.yaw) * cp * s.speed, std::cos(s.yaw) * cp * s.speed, sp * s.speed));
}

// ---- Spawner: aircraft in the air, alarm off. method: worldsmith, vehicle.rs (air_start, 150 m up, engine on, a plane at
// 50 m/s); palmline, spawn.rs (SET_VEHICLE_ALARM off) ----------------------------------------------------------------------
bool g_airSpawn = false;
bool g_noAlarm = false;
constexpr float kAirHeight = 150.f;
// 0 not an aircraft, 1 helicopter, 2 plane. Kerosene's list categories, and by name the aircraft under Emergency & Military.
int aircraftKind(uint64_t key) {
    const models::Model* m = models::find(models::VEHICLES, key);
    if (!m) return 0;
    if (m->category == "Helicopters") return 1;
    if (m->category == "Planes") return 2;
    if (m->name == "lazer") return 2;
    static const char* const kHelis[] = {"buzzard", "cargobob", "crake", "maverick", "polmav", "valkyrie"};
    for (const char* h : kHelis) if (m->name == h) return 1;
    return 0;
}
void airStart(const Vehicle& v) {
    const int kind = aircraftKind(game::modelOf(v));
    const Vector3 p = game::coords(v);
    game::teleport(v, game::vec(p.x, p.y, p.z + kAirHeight));
    if (game::vehicle() != v) {
        PED::SET_PED_INTO_VEHICLE(game::me(), v, -1);
        for (int i = 0; i < 20 && game::vehicle() != v; ++i) WAIT(0);
    }
    VEHICLE::SET_VEHICLE_ENGINE_ON(v, TRUE, TRUE, FALSE);
    if (kind == 2) VEHICLE::SET_VEHICLE_FORWARD_SPEED(v, 50.f, FALSE);
    util::log("more_vehicle: aircraft spawned %.0f m up%s", kAirHeight, kind == 2 ? ", at 50 m/s" : "");
}

double g_nextSlow = 0;

bool anyOn() {
    return g_lights != 0 || g_hazards || g_keepEngine || g_neon || g_opacity != 0 || g_noDents || g_freeze || g_cruise ||
           g_brake || g_fly || g_sirenCheck != 0;
}
}  // namespace

bool isAircraft(uint64_t key) { return aircraftKind(key) != 0; }

bool holding(const Vehicle& v) {
    if (!v.valid()) return false;
    return (g_freeze && g_frozen == v) || (g_brake && v == game::vehicle()) || (g_flight.on && g_flight.v == v);
}

void onSpawned(const Vehicle& v, bool aircraft) {
    if (!alive(v)) return;
    if (g_noAlarm) VEHICLE::SET_VEHICLE_ALARM(v, FALSE);
    if (g_airSpawn && aircraft) airStart(v);
}

void tick(double now) {
    if (!anyOn()) return;
    sirenCheck(now);
    const Vehicle v = game::vehicle();
    const bool slow = now >= g_nextSlow;
    if (slow) g_nextSlow = now + 1.0;

    g_lightsHold.step(g_lights != 0, v, slow, setLights);
    g_hazardsHold.step(g_hazards, v, slow, setHazards);
    g_keepHold.step(g_keepEngine, v, slow, setKeepEngine);
    g_neonHold.step(g_neon, v, slow, setNeon);
    g_dentsHold.step(g_noDents, v, slow, setNoDents);
    if (!noclip::active()) {  // Noclip sets its own transparency on the vehicle
        g_opacityHold.step(g_opacity != 0, v, slow, setOpacity);
        if (g_freeze && slow) freezeStep(v);
    }

    // Freeze In Place wins over the Flying Car: a frozen car isn't flown (it was turned and banked where it hung).
    const bool frozenHere = g_freeze && v.valid() && g_frozen == v;
    if (g_fly && !frozenHere) flyStep(v, now);
    else if (frozenHere) g_flight.on = false;
    const bool flying = g_flight.on;
    if (g_cruise && !flying) {
        // Auto Drive slows for turns, lights and traffic: Cruise Control pushing back up to its speed would fight it.
        if (vautodrive::active()) cruiseStop("Cruise Control off: Auto Drive is driving");
        else cruiseStep(v);
    }
    if (g_brake && !flying && v.valid()) VEHICLE::SET_VEHICLE_FORWARD_SPEED(v, 0.f, FALSE);
}

void reset() {
    g_lightsHold.off(setLights);
    g_hazardsHold.off(setHazards);
    g_keepHold.off(setKeepEngine);
    g_neonHold.off(setNeon);
    g_dentsHold.off(setNoDents);
    g_opacityHold.off(setOpacity);
    freezeOff();
    g_lights = g_opacity = 0;
    g_hazards = g_keepEngine = g_neon = g_noDents = g_freeze = false;
    cruiseStop(nullptr);
    g_brake = g_fly = false;
    g_flight = Flight{};
    g_flyArmed = true;
    g_airSpawn = g_noAlarm = false;
    g_sirenCheck = 0;
}

void rows(ui::Menu& m) {
    static int s_controls = -1;
    if (s_controls < 0) {
        s_controls = ui::create("Vehicle Controls", "vehicle_controls");
        ui::get(s_controls)
            .action("Engine On / Off", "Starts or stops the engine of the vehicle you're in.", engineToggle).exp()
            .list("Headlights", &g_lights, {"Game", "Always On", "Always Off"}, "Headlights of the vehicle you're in. Game: "
                  "the game decides, as usual. Kept on every vehicle you get into.", [] {
                if (g_lights == 0) g_lightsHold.off(setLights);
                else g_lightsHold.now(game::vehicle(), setLights);
            }).exp()
            .action("Open / Shut Doors", "Opens every door, the bonnet and the boot of the vehicle you're in, or shuts them "
                    "all if any is open.", doorsToggle).exp()
            .list("Break Off Door", &g_breakDoor, {"Front Left", "Front Right", "Rear Left", "Rear Right", "Bonnet", "Boot"},
                  "Pick a door, then select: it breaks off the vehicle you're in and falls to the ground. A repair puts it "
                  "back.").onEnter(breakDoor).noSave().exp()
            .toggle("Hazard Lights", &g_hazards, "Both indicators of the vehicle you're in flash. Kept on every vehicle you "
                    "get into; off turns them off.", [] {
                if (g_hazards) g_hazardsHold.now(game::vehicle(), setHazards);
                else g_hazardsHold.off(setHazards);
            }).exp()
            .toggle("Keep Engine Running", &g_keepEngine, "The engine of the vehicle you're in keeps running when you get "
                    "out.", [] {
                if (g_keepEngine) g_keepHold.now(game::vehicle(), setKeepEngine);
                else g_keepHold.off(setKeepEngine);
            }).exp()
            .toggle("Neon Lights", &g_neon, "Turns on the neon underglow on all four sides of the vehicle you're in. Only "
                    "shows on vehicles that have neon fitted.", [] {
                if (g_neon) g_neonHold.now(game::vehicle(), setNeon);
                else g_neonHold.off(setNeon);
            }).exp()
            .action("Siren On / Off", "Switches the siren of the vehicle you're in on or off. Only a vehicle with a siren "
                    "(a police car, or one given Police Siren) can sound one; Kerosene says whether it took.", sirenToggle).exp()
            .list("Vehicle Opacity", &g_opacity, {"Solid", "80%", "60%", "40%", "20%", "Invisible"}, "How see-through the "
                  "vehicle you're in is; Invisible: it isn't drawn at all. You and your passengers are still drawn. The vehicle "
                  "you get out of keeps it until you get into another one.", [] {
                if (g_opacity == 0) g_opacityHold.off(setOpacity);
                else if (!noclip::active()) g_opacityHold.now(game::vehicle(), setOpacity);  // else after Noclip (tick)
            }).exp();
    }
    m.link("Vehicle Controls", s_controls, "Engine, headlights, doors, hazard lights, neon, the siren and how see-through "
           "the vehicle is.")
        .action("Get Into Nearest Vehicle", "Puts you straight into the driver's seat of the nearest vehicle within 30 m, "
                "with no door animation. Not when someone is driving it.", getInNearest).exp()
        .action("Bring Nearest Vehicle", "Moves the nearest vehicle 3 to 400 m away to just in front of you.", bringNearest).exp()
        .action("Flip And Settle", "Puts the vehicle you're in back on its wheels and settles it on the ground, the game's "
                "own way.", flipAndSettle).exp()
        .toggle("Freeze In Place", &g_freeze, "The vehicle you're in stays exactly where it is, even in mid-air, until you "
                "switch this off.", [] {
            if (g_freeze) freezeStep(game::vehicle());
            else freezeOff();
        }).noSave().exp()
        .toggle("Flying Car", &g_fly, "Drive fast (65 km/h or more), hold the throttle and pull back to take off. In the "
                "air: W / S or the triggers for throttle and brake, Up / Down or the left stick to pitch, Left / Right to "
                "bank and turn. Slow down off the throttle to land.", [] {
            if (!g_fly) g_flight = Flight{};
        }).exp();
}

void performanceRows(ui::Menu& m) {
    m.toggle("Cruise Control", &g_cruise, "Holds the speed you're driving at. Speeding up raises it; braking hard lets go "
             "and switches this off, as does leaving the driver's seat.", [] {
            g_cruiseHold = -1.f;
            g_cruiseV = Vehicle{};
            if (g_cruise) g_brake = false;
        }).noSave().exp()
        .toggle("Hold Brake", &g_brake, "While on, the vehicle you're in is held at a dead stop.", [] {
            if (g_brake) cruiseStop(nullptr);
        }).noSave().exp()
        .action("Launch", "Throws the vehicle you're in up and forward.", launch).exp();
}

void protectionRows(ui::Menu& m) {
    m.toggle("No Dents or Fires", &g_noDents, "The vehicle you're in is made stronger, its body doesn't dent, its lights "
             "don't break and its engine and petrol tank can't catch fire.", [] {
        if (g_noDents) g_dentsHold.now(game::vehicle(), setNoDents);
        else g_dentsHold.off(setNoDents);
    }).exp();
}

void spawnerRows(ui::Menu& m) {
    m.toggle("Spawn Aircraft In The Air", &g_airSpawn, "Helicopters and planes you spawn appear 150 m up with the engine "
             "running and you in the pilot's seat; a plane already flying.").exp()
        .toggle("Spawned Cars Alarm Off", &g_noAlarm, "Every vehicle you spawn has its alarm switched off.").exp();
}

}  // namespace more_vehicle
