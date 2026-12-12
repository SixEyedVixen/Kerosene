// Kerosene - more World options: the game's HUD, cutscene skip, camera shake, screen looks, ocean waves and flood,
// fireworks, trains and boats, aggressive traffic, the traffic cap, the game's own area clear, the clock's speed, the
// date and the radio's next track.
//
// The methods (which natives, their arguments and the order of the calls) follow these mods, used as research; this
// C++ is Kerosene's own (see release/THIRD-PARTY.txt):
//   worldsmith by worldsmithh (https://github.com/worldsmithh/WorldSmithTrainerVI, GPL-3.0-or-later)
//   palmline by Raxu14 (https://github.com/Raxu14/palmline, GPL-3.0-or-later)
//   VImenu by PEVsufferer (https://github.com/PEVsufferer/VImenu, GPL-3.0)
//   GotTwoApples by TideOPL (https://github.com/TideOPL/GotTwoApples, GPL-3.0-or-later)
// Every row is marked experimental: none of these was confirmed in game by Kerosene yet.
#include "kerosene.h"
#include "more_world.h"

#include <cmath>

namespace more_world {
namespace {

bool yes(BOOL r) { return (r & 0xFF) != 0; }  // a BOOL result: only its low byte is meaningful
template <typename T>
std::vector<std::string> names(const T& arr) { return std::vector<std::string>(std::begin(arr), std::end(arr)); }

// ---- Hide the game's HUD ----------------------------------------------------------------------------------------
// method: worldsmith by worldsmithh, toggles.rs (HIDE_HUD): PHOTO_MODE_THIS_FRAME (0x21A3A4042A77F3DC) every frame;
// nothing to undo, the HUD comes back the frame it isn't called.
bool g_hideHud = false;

// ---- Skip cutscenes ------------------------------------------------------------------------------------------------
// method: worldsmith by worldsmithh, toggles.rs (skip_cutscene), with palmline by Raxu14's additions, toggles.rs: while
// IS_CUTSCENE_PLAYING (0x5729033625EDA6F2), INPUT_SKIP_CUTSCENE is pressed through SET_CONTROL_VALUE_NEXT_FRAME in a
// 2 s on / 0.5 s off rhythm; never while the screen is faded out (it may be loading), and given up after 10 s.
constexpr uint32_t kInputSkipCutscene = 0xCDC4E4E9u;
constexpr double kSkipGiveUp = 10.0;
bool g_skipScenes = false;
double g_sceneAt = 0;
bool g_sceneGaveUp = false;

// ---- No camera shake ----------------------------------------------------------------------------------------------
// method: palmline by Raxu14, toggles.rs (NO_SHAKE): STOP_GAMEPLAY_CAM_SHAKING(TRUE) every frame. Nothing to restore.
bool g_noShake = false;

// ---- Screen looks (timecycle modifiers) ---------------------------------------------------------------------------
// method: worldsmith by worldsmithh, toggles.rs (LOOKS, looks, looks_off): SET_TIMECYCLE_MODIFIER (0xDF6B189FEBC2F881)
// with the modifier's hash, put back once a second if the slot is empty; cleared only while the slot holds ours. The
// slot is shared with Weather's Rain / Snow looks and with the story: whoever holds it first keeps it.
const char* const kLookNames[] = {"Off", "Black and White", "Old Film", "Film Noir", "Vivid", "Flashback", "Party", "Drug Trip",
                                  "Hell Trip", "Scuba Mask", "High Contrast", "Binoculars", "Security Camera", "Drone Camera", "Busted"};
const uint32_t kLookHashes[] = {0, 0x35E3B679u, 0x00AB9944u, 0x39750ADAu, 0x654F85D1u, 0xDC7BD633u, 0x4DE35220u, 0xD554BCE7u,
                                0x41FE5D25u, 0xD4479D4Cu, 0x4F59E1C7u, 0xBC20DB97u, 0x5010EBCEu, 0xDCC2CD8Fu, 0xB10B8920u};
int g_look = 0, g_lookOn = 0;  // chosen, and applied
int g_lookIndex = -1;          // the slot's index once ours is in it
bool g_lookWaitTold = false;
double g_nextLook = 0;

void clearLook() {
    if (g_lookIndex >= 0 && GRAPHICS::GET_TIMECYCLE_MODIFIER_INDEX() == g_lookIndex) GRAPHICS::CLEAR_TIMECYCLE_MODIFIER();
    g_lookIndex = -1;
}

void lookTick(double now) {
    const bool changed = g_look != g_lookOn;
    if (changed) {
        clearLook();
        g_lookOn = g_look;
        g_lookWaitTold = false;
    }
    if (g_lookOn == 0 || (!changed && now < g_nextLook)) return;
    g_nextLook = now + 1.0;
    const int index = GRAPHICS::GET_TIMECYCLE_MODIFIER_INDEX();
    if (index >= 0 && index == g_lookIndex) return;  // ours is still on
    if (index >= 0) {                                 // a mission's, or Weather's Rain / Snow look
        if (changed && !g_lookWaitTold) {
            g_lookWaitTold = true;
            util::notify("Another screen look is on (a mission's, or Weather's): %s comes on once it ends", kLookNames[g_lookOn]);
        }
        g_lookIndex = -1;
        return;
    }
    GRAPHICS::_0xDF6B189FEBC2F881(int(kLookHashes[g_lookOn]));
    g_lookIndex = GRAPHICS::GET_TIMECYCLE_MODIFIER_INDEX();
}

// ---- Ocean waves and flood ------------------------------------------------------------------------------------------
// method: worldsmith by worldsmithh, world.rs (BEAUFORT, FLOOD, set_waves, set_flood, water_reset):
// _OVERRIDE_OCEAN_BEAUFORT_SCALE (0x077EC09603F21411)(scale, scale >= 0), -1 handing the sea back to the weather, and
// _SET_GLOBAL_WATER_HEIGHT_OFFSET (0x0E6AB09603F21411)(metres), 0 for the normal sea level. Kerosene sends them again
// every 5 s while set (cheap, in case the game puts its own back) and once more at the normal values when set back.
const int kBeaufort[] = {-1, 0, 3, 6, 9, 12};
const char* const kWaveNames[] = {"Game's own", "Glassy Calm", "Gentle", "Rough", "Storm", "Hurricane"};
const float kFlood[] = {0.f, 2.f, 5.f, 10.f, 25.f};
const char* const kFloodNames[] = {"Normal", "+2 m", "+5 m", "+10 m", "+25 m"};
int g_waves = 0, g_flood = 0;
int g_wavesSent = 0, g_floodSent = 0;  // what the game has now (0: its own)
bool g_waterDirty = false;
double g_nextWater = 0;

void sendWaves(int i) {
    const int scale = kBeaufort[i];
    _UNNAMED::_0x077EC09603F21411(scale, scale >= 0 ? TRUE : FALSE);
    g_wavesSent = i;
}
void sendFlood(int i) {
    VEHICLE::_0x0E6AB09603F21411(kFlood[i]);
    g_floodSent = i;
}

void waterTick(double now) {
    if (!g_waterDirty && now < g_nextWater) return;
    g_waterDirty = false;
    g_nextWater = now + 5.0;
    if (g_waves != 0 || g_wavesSent != 0) sendWaves(g_waves);
    if (g_flood != 0 || g_floodSent != 0) sendFlood(g_flood);
}

// ---- Firework show -------------------------------------------------------------------------------------------------
// method: GotTwoApples by TideOPL, hook.rs (apply_launch_firework_show): six firework explosions (type 21) on a 10 m
// ring centred 14 m ahead of you, burst i at angle i * 60 degrees and 18 + 3i m up; here through ADD_EXPLOSION.
constexpr int kExpFirework = 21;
void fireworks() {
    const Ped me = game::me();
    if (!game::exists(me)) return;
    for (int i = 0; i < 6; ++i) {
        const float a = float(i) * 6.2831853f / 6.f, r = 10.f;
        const Vector3 at = game::offset(me, std::cos(a) * r, std::sin(a) * r + 14.f, 18.f + 3.f * float(i));
        FIRE::ADD_EXPLOSION(at, kExpFirework, 1.0f, TRUE, FALSE, 0.5f);
    }
    util::toast("Fireworks!");
}

// ---- No trains / no boats ------------------------------------------------------------------------------------------
// method: worldsmith by worldsmithh, toggles.rs (apply / restore): SET_RANDOM_TRAINS(FALSE) and SET_RANDOM_BOATS(FALSE)
// when switched on and every second after; TRUE once when switched off.
bool g_noTrains = false, g_noBoats = false;
double g_nextTransport = 0;

// ---- Aggressive traffic --------------------------------------------------------------------------------------------
// method: worldsmith by worldsmithh, world.rs (traffic_tick): every 2 s, the driver of each vehicle within 150 m (not
// you, not your bodyguards) gets SET_DRIVER_AGGRESSIVENESS 1.0, SET_DRIVER_ABILITY 1.0 and SET_DRIVE_TASK_CRUISE_SPEED
// 40; switched off, each driver touched (up to 300 remembered) gets 0.0, 0.5 and 20 back.
constexpr float kAggroRadius = 150.f;
constexpr size_t kAggroKeep = 300;
bool g_aggro = false;
std::vector<Ped> g_aggroDrivers;
double g_nextAggro = 0;

bool skipDriver(const Ped& d) {
    return !d.valid() || d == game::me() || d == game::basePed() || yes(PED::IS_PED_A_PLAYER(d)) || bodyguards::isBodyguard(d);
}

void aggroTick() {
    const Ped me = game::me();
    if (!game::exists(me)) return;
    const Vector3 c = game::coords(me);
    const Vehicle mine = game::vehicle();
    // The nearby lists are short: yours, then the vehicles a few of the peds around you see.
    std::vector<Vehicle> cars = game::nearbyVehicles(kAggroRadius, 48);
    const std::vector<Ped> around = game::nearbyPeds(kAggroRadius, 8);
    for (size_t i = 0; i < around.size() && i < 6; ++i)
        for (const Vehicle& v : game::vehiclesNear(around[i], 16))
            if (std::find(cars.begin(), cars.end(), v) == cars.end()) cars.push_back(v);
    for (const Vehicle& v : cars) {
        if (!v.valid() || v == mine || !game::exists(v) || game::dist(game::coords(v), c) > kAggroRadius) continue;
        const Ped d = VEHICLE::GET_DRIVER_OF_VEHICLE(v);
        if (skipDriver(d) || !game::exists(d)) continue;
        PED::SET_DRIVER_AGGRESSIVENESS(d, 1.0f);
        PED::SET_DRIVER_ABILITY(d, 1.0f);
        TASK::SET_DRIVE_TASK_CRUISE_SPEED(d, 40.0f);
        if (std::find(g_aggroDrivers.begin(), g_aggroDrivers.end(), d) == g_aggroDrivers.end()) g_aggroDrivers.push_back(d);
    }
    if (g_aggroDrivers.size() > kAggroKeep) g_aggroDrivers.erase(g_aggroDrivers.begin(), g_aggroDrivers.end() - kAggroKeep);
}

void calmTraffic() {
    for (const Ped& d : g_aggroDrivers)
        if (game::exists(d)) {
            PED::SET_DRIVER_AGGRESSIVENESS(d, 0.0f);
            PED::SET_DRIVER_ABILITY(d, 0.5f);
            TASK::SET_DRIVE_TASK_CRUISE_SPEED(d, 20.0f);
        }
    g_aggroDrivers.clear();
}

// ---- Lift the traffic cap ------------------------------------------------------------------------------------------
// method: VImenu by PEVsufferer, sandbox.cpp: above 1x the vehicle density also needs
// _SET_VEHICLE_DENSITY_MULTIPLIER_CAP (0x5500241FDEFFE663) raised; it is put back to 1.0 once afterwards. Kerosene's
// Traffic Density (x1.5, x2) holds the per-frame multipliers already: this only raises the cap, to 2.0, once a second.
bool g_liftCap = false;
double g_nextCap = 0;

// ---- The game's own area clear -------------------------------------------------------------------------------------
// method: VImenu by PEVsufferer, sandbox.cpp (ClearArea): your vehicle made a mission entity first (so the clear leaves
// it), then CLEAR_AREA with the 64-bit mask 0x00000007FF7FDD37 (bits 32-34 too: ViceHook's wrapper takes an int, so
// the native is invoked directly) and CLEAR_AREA_OF_PEDS (0x13EF4B1E67AE2185)(pos, r, TRUE, FALSE, 0).
constexpr uint64_t kClearAllMask = 0x00000007FF7FDD37ull;
constexpr float kGameClearR = 100.f;

bool keepVehicle(const Vehicle& v) {  // true: made a mission entity here (given back after the clear)
    if (!v.valid() || !game::exists(v) || yes(ENTITY::IS_ENTITY_A_MISSION_ENTITY(v))) return false;
    ENTITY::SET_ENTITY_AS_MISSION_ENTITY(v, TRUE, FALSE);
    return true;
}
void giveBack(const Vehicle& v) {  // the way game.cpp lets a borrowed ped go: the game may remove it again as it likes
    if (!v.valid() || !game::exists(v)) return;
    Entity ref = v;
    ENTITY::SET_ENTITY_AS_NO_LONGER_NEEDED(reinterpret_cast<Any>(&ref));
}

void gameClear() {
    const Ped me = game::me();
    if (!game::exists(me)) return;
    const Vehicle cur = game::vehicle(), last = PLAYER::GET_PLAYERS_LAST_VEHICLE();
    const bool keptCur = keepVehicle(cur), keptLast = keepVehicle(last);
    const Vector3 c = game::coords(me);
    vh::invoke<void>(0x15882A4EC477D569ull, c, kGameClearR, kClearAllMask);  // MISC::CLEAR_AREA with all 64 bits
    PED::_0x13EF4B1E67AE2185(c, kGameClearR, TRUE, FALSE, FALSE);          // CLEAR_AREA_OF_PEDS
    if (keptCur) giveBack(cur);
    if (keptLast) giveBack(last);
    util::log("more_world: game's clear %.0f m, mask 0x%016llX", kGameClearR, (unsigned long long)kClearAllMask);
    util::notify("The game cleared %.0f m around you", kGameClearR);
}

// ---- Clock speed ---------------------------------------------------------------------------------------------------
// method: worldsmith by worldsmithh, sky.rs (set): SET_MS_PER_GAME_MINUTE (0xB7253097FB1124C7)(seconds an hour * 1000 /
// 60) and RESET_MS_PER_GAME_MINUTE (0xD20E6BAF34F4CF18) for the game's own; the presets as GotTwoApples by TideOPL
// (menu.rs). Kerosene checks it every 2 s with GET_MILLISECONDS_PER_GAME_MINUTE and sends it again if the game moved it.
const int kMsPerMinute[] = {0, 167, 500, 1000, 2000, 5000, 15000, 60000};
const char* const kHourNames[] = {"Game's own", "10 s (a 4-minute day)", "30 s", "1 min", "2 min", "5 min", "15 min", "1 hour (real time)"};
int g_hourLen = 0, g_hourLenSent = 0;
bool g_clockDirty = false;
double g_nextClock = 0;

void clockTick(double now) {
    if (!g_clockDirty && now < g_nextClock) return;
    g_clockDirty = false;
    g_nextClock = now + 2.0;
    if (g_hourLen == 0) {
        if (g_hourLenSent != 0) { CAM::_0xD20E6BAF34F4CF18(); g_hourLenSent = 0; }  // RESET_MS_PER_GAME_MINUTE
        return;
    }
    if (g_hourLenSent != g_hourLen || CLOCK::GET_MILLISECONDS_PER_GAME_MINUTE() != kMsPerMinute[g_hourLen]) {
        CLOCK::_SET_MILLISECONDS_PER_GAME_MINUTE(kMsPerMinute[g_hourLen]);
        g_hourLenSent = g_hourLen;
    }
}

// ---- The date ------------------------------------------------------------------------------------------------------
// method: worldsmith by worldsmithh, sky.rs (wanted, put_date, old_date): the year 1970-2499 and the day checked against
// the month, then SET_CLOCK_DATE(day, month - 1, year); the date before is kept to put back. GET_CLOCK_MONTH is 0-based.
int g_day = 1, g_month = 1, g_year = 2026;
bool g_dateRead = false;
bool g_haveOld = false;
int g_oldDay = 1, g_oldMonth = 1, g_oldYear = 2026;

int daysIn(int month, int year) {
    static const int kDays[] = {31, 28, 31, 30, 31, 30, 31, 31, 30, 31, 30, 31};
    if (month < 1 || month > 12) return 0;
    if (month == 2 && year % 4 == 0 && (year % 100 != 0 || year % 400 == 0)) return 29;
    return kDays[month - 1];
}

void readDate(int* d, int* m, int* y) {
    *d = CLOCK::GET_CLOCK_DAY_OF_MONTH();
    *m = CLOCK::GET_CLOCK_MONTH() + 1;
    *y = CLOCK::GET_CLOCK_YEAR();
}

std::string dateText(int d, int m, int y) { return util::fmt("%d.%d.%d", d, m, y); }

void setDate() {
    if (g_year < 1970 || g_year > 2499) return util::notify("Date not set: the game takes the years 1970 to 2499");
    if (g_day > daysIn(g_month, g_year)) return util::notify("Date not set: that month has no day %d", g_day);
    int d, m, y;
    readDate(&d, &m, &y);
    if (!g_haveOld) { g_haveOld = true; g_oldDay = d; g_oldMonth = m; g_oldYear = y; }
    CLOCK::SET_CLOCK_DATE(g_day, g_month - 1, g_year);
    int nd, nm, ny;
    readDate(&nd, &nm, &ny);
    util::log("more_world: date %s (was %s), reads %s", dateText(g_day, g_month, g_year).c_str(), dateText(d, m, y).c_str(),
              dateText(nd, nm, ny).c_str());
    util::notify("Date set to %s (was %s)", dateText(g_day, g_month, g_year).c_str(), dateText(d, m, y).c_str());
}

void oldDate() {
    if (!g_haveOld) return util::notify("No old date kept: the date wasn't changed here");
    CLOCK::SET_CLOCK_DATE(g_oldDay, g_oldMonth - 1, g_oldYear);
    g_haveOld = false;
    g_day = g_oldDay; g_month = g_oldMonth; g_year = g_oldYear;
    util::notify("Date back to %s", dateText(g_oldDay, g_oldMonth, g_oldYear).c_str());
}

// ---- Radio: next track ---------------------------------------------------------------------------------------------
// method: worldsmith by worldsmithh, world.rs (radio_next): the station from 0x0329D4DB2FC4C2D5 (ViceHook calls it
// GET_PLAYER_RADIO_STATION_GENRE; worldsmith reads it as the station's hash, 0 with the radio off), the time left of the
// track from 0xC5B48E0FBDE625BF, then _SKIP_RADIO_STATION_FORWARD (0x26B0B99597630CA0)(station, left + 1).
void radioNext() {
    const int station = AUDIO::GET_PLAYER_RADIO_STATION_GENRE();
    if (station == 0) return util::notify("The radio is off");
    const float left = _UNNAMED::_0xC5B48E0FBDE625BF(station);
    const float skip = (std::isfinite(left) && left > 0.f ? left : 0.f) + 1.0f;
    const bool ok = yes(AUDIO::_0x26B0B99597630CA0(station, skip));
    util::log("more_world: radio station 0x%08X, %.1f left, skip %s", uint32_t(station), left, ok ? "ok" : "refused");
    util::toast("Next track");
}

bool anyOn() {
    return g_hideHud || g_skipScenes || g_noShake || g_look != 0 || g_lookOn != 0 || g_waves != 0 || g_wavesSent != 0 ||
           g_flood != 0 || g_floodSent != 0 || g_waterDirty || g_noTrains || g_noBoats || g_aggro || g_liftCap ||
           g_hourLen != 0 || g_hourLenSent != 0 || g_clockDirty;
}
}  // namespace

void tick(double now) {
    if (!g_dateRead && game::me().valid()) {  // once: the date rows start at the game's date
        g_dateRead = true;
        readDate(&g_day, &g_month, &g_year);
        if (g_month < 1 || g_month > 12 || g_day < 1 || g_day > 31) { g_day = 1; g_month = 1; }
        if (g_year < 1970 || g_year > 2499) g_year = 2026;
    }
    if (!anyOn()) return;
    if (!game::me().valid()) return;

    if (g_hideHud) GRAPHICS::_0x21A3A4042A77F3DC();  // PHOTO_MODE_THIS_FRAME
    if (g_noShake) CAM::STOP_GAMEPLAY_CAM_SHAKING(TRUE);

    if (g_skipScenes) {
        if (!yes(AUDIO::_0x5729033625EDA6F2())) {  // IS_CUTSCENE_PLAYING
            g_sceneAt = 0;
            g_sceneGaveUp = false;
        } else {
            const bool faded = yes(CAM::IS_SCREEN_FADED_OUT());
            if (g_sceneAt == 0 && !faded) { g_sceneAt = now; util::log("more_world: cutscene playing, holding skip"); }
            if (g_sceneAt != 0) {
                const double held = now - g_sceneAt;
                if (!faded && held < kSkipGiveUp && std::fmod(held, 2.5) < 2.0)
                    PAD::SET_CONTROL_VALUE_NEXT_FRAME(0, kInputSkipCutscene, 1.0f);
                else if (held >= kSkipGiveUp && !g_sceneGaveUp) {
                    g_sceneGaveUp = true;
                    util::log("more_world: the cutscene didn't skip in 10 s, leaving it alone");
                }
            }
        }
    }

    if (g_look != 0 || g_lookOn != 0) lookTick(now);
    if (g_waves != 0 || g_wavesSent != 0 || g_flood != 0 || g_floodSent != 0 || g_waterDirty) waterTick(now);
    if (g_hourLen != 0 || g_hourLenSent != 0 || g_clockDirty) clockTick(now);

    if ((g_noTrains || g_noBoats) && now >= g_nextTransport) {
        g_nextTransport = now + 1.0;
        if (g_noTrains) VEHICLE::SET_RANDOM_TRAINS(FALSE);
        if (g_noBoats) VEHICLE::SET_RANDOM_BOATS(FALSE);
    }
    if (g_liftCap && now >= g_nextCap) {
        g_nextCap = now + 1.0;
        VEHICLE::_0x5500241FDEFFE663(2.0f);  // _SET_VEHICLE_DENSITY_MULTIPLIER_CAP
    }
    if (g_aggro && now >= g_nextAggro) {
        g_nextAggro = now + 2.0;
        aggroTick();
    }
}

void reset() {
    g_hideHud = g_skipScenes = g_noShake = false;
    g_sceneAt = 0;
    g_sceneGaveUp = false;
    g_look = g_lookOn = 0;
    clearLook();
    g_waves = g_flood = 0;
    if (g_wavesSent != 0) sendWaves(0);
    if (g_floodSent != 0) sendFlood(0);
    g_waterDirty = false;
    if (g_noTrains) { g_noTrains = false; VEHICLE::SET_RANDOM_TRAINS(TRUE); }
    if (g_noBoats) { g_noBoats = false; VEHICLE::SET_RANDOM_BOATS(TRUE); }
    if (g_aggro) { g_aggro = false; calmTraffic(); }
    if (g_liftCap) { g_liftCap = false; VEHICLE::_0x5500241FDEFFE663(1.0f); }
    g_hourLen = 0;
    g_clockDirty = false;
    if (g_hourLenSent != 0) { CAM::_0xD20E6BAF34F4CF18(); g_hourLenSent = 0; }  // RESET_MS_PER_GAME_MINUTE
}

void rows(ui::Menu& m) {
    m.toggle("Hide the Game's HUD", &g_hideHud,
             "Hides the game's whole HUD (radar, prompts, markers) while on, the way photo mode does, held every frame. "
             "Kerosene's menu stays. Off: the HUD comes straight back.")
        .noSave()  // never hides the HUD by itself at a start (Remember Options)
        .exp()
        .toggle("No Camera Shake", &g_noShake, "Stops the camera shaking from explosions, rough roads and hits (held every frame).")
        .exp()
        .list("Screen Look", &g_look, names(kLookNames),
              "Puts a filter over the game: black and white, old film, a drug trip, a security camera... It shares the "
              "game's one filter slot with missions and Weather's Rain and Snow looks: if one of those holds it, yours "
              "comes on when it ends. Off takes yours away.")
        .exp()
        .list("Ocean Waves", &g_waves, names(kWaveNames),
              "How rough the sea is, from glassy calm to hurricane waves. Game's own hands the sea back to the weather.",
              [] { g_waterDirty = true; })
        .exp()
        .list("Flood", &g_flood, names(kFloodNames),
              "Raises the sea level by that much. It may only raise how the water looks, not where you can swim. Normal "
              "puts the sea back.",
              [] { g_waterDirty = true; })
        .exp()
        .action("Firework Show", "Fires six firework bursts into the sky in front of you.", [] { fireworks(); })
        .exp();
}

void populationRows(ui::Menu& m) {
    m.toggle("No Trains", &g_noTrains, "No new random trains are created. Trains already running stay. Off lets them come back.",
             [] { if (!g_noTrains) VEHICLE::SET_RANDOM_TRAINS(TRUE); else g_nextTransport = 0; })
        .exp()
        .toggle("No Boats", &g_noBoats, "No new random boats are created. Boats already out stay. Off lets them come back.",
                [] { if (!g_noBoats) VEHICLE::SET_RANDOM_BOATS(TRUE); else g_nextTransport = 0; })
        .exp()
        .toggle("Aggressive Traffic", &g_aggro,
                "The drivers within 150 m drive fast and aggressively (checked every 2 s). Off calms the drivers it "
                "touched back down. Not your bodyguards.",
                [] { if (!g_aggro) calmTraffic(); else g_nextAggro = 0; })
        .exp()
        .toggle("Lift the Traffic Cap", &g_liftCap,
                "Raises the game's limit on traffic density to 2x, so Traffic Density x1.5 and x2 above can really go "
                "past Normal. Off puts the game's limit back.",
                [] { if (!g_liftCap) VEHICLE::_0x5500241FDEFFE663(1.0f); else g_nextCap = 0; })
        .exp();
}

void clearRows(ui::Menu& m) {
    m.action("Game's Own Clear (100 m)",
             "Runs only the game's own clear of the area, 100 m around you, with every kind of thing it knows (peds, "
             "vehicles, objects, fires, projectiles) and its clear of peds. Your current and last vehicle are kept. Story "
             "mission characters may go too.",
             [] { gameClear(); })
        .exp();
}

void timeRows(ui::Menu& m) {
    m.list("Game Hour Lasts", &g_hourLen, names(kHourNames),
           "How long one game hour takes in real time: a 4-minute day up to real time. Game's own gives the game its "
           "normal speed back. Freeze Clock still stops the clock.",
           [] { g_clockDirty = true; })
        .noSave()  // the clock always starts as the game has it (Remember Options, as Freeze Clock and Game Speed)
        .exp()
        .info("Game Hour Now", "How long a game hour lasts now, as the game reads it.",
              [] {
                  const int ms = CLOCK::GET_MILLISECONDS_PER_GAME_MINUTE();
                  const double s = ms * 60.0 / 1000.0;
                  return s >= 120.0 ? util::fmt("%.1f min", s / 60.0) : util::fmt("%.0f s", s);
              })
        .info("Game Date", "The game's date now (day.month.year).",
              [] { int d, mo, y; readDate(&d, &mo, &y); return dateText(d, mo, y); })
        .integer("Day", &g_day, 1, 31, 1, "%d", "The day Set Date puts in.")
        .noSave()
        .integer("Month", &g_month, 1, 12, 1, "%d", "The month Set Date puts in.")
        .noSave()
        .integer("Year", &g_year, 1970, 2499, 1, "%d", "The year Set Date puts in (the game takes 1970 to 2499).")
        .noSave()
        .action("Set Date", "Puts the day, month and year above into the game. The date before is kept for Old Date.",
                [] { setDate(); })
        .exp()
        .action("Old Date", "Puts back the date the game had before Set Date.", [] { oldDate(); })
        .exp();
}

void missionRows(ui::Menu& m) {
    m.toggle("Skip Cutscenes", &g_skipScenes,
             "Holds the cutscene skip for you whenever a cutscene plays (2 s on, half a second off). Never while the screen "
             "is black, and it gives up on a cutscene that hasn't skipped after 10 s.",
             [] { g_sceneAt = 0; g_sceneGaveUp = false; })
        .exp();
}

void vehicleRows(ui::Menu& m) {
    m.action("Radio: Next Track", "Skips the radio to the next song on the station you're listening to.", [] { radioNext(); })
        .exp();
}

}  // namespace more_world
