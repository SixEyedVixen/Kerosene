// Kerosene - criminal status, weapons anywhere, clean / filthy and auto-skip on fail.
//
// The native ids, their arguments and the order of the calls follow worldsmith by worldsmithh
// (https://github.com/worldsmithh/WorldSmithTrainerVI, GPL-3.0-or-later; core/src/wanted.rs, toggles.rs, mission.rs),
// see release/THIRD-PARTY.txt; this C++ is Kerosene's own. The rows go into the menus they belong to (Player > Wanted
// Level, Weapons, Vehicle Options, Mission) through the *Rows() functions at the end; Remember Options keeps them.
// (Fast Health Regeneration and the Armour Vest from the same pull request are in player.cpp since 0.11.0.)
#include "kerosene.h"

#include <cmath>
#include <cstring>

namespace extras {
namespace {

uint64_t f(float x) { uint32_t b; std::memcpy(&b, &x, 4); return b; }
bool b8(uint64_t c) { return (c & 0xFF) != 0; }
template <typename... A> uint64_t call(uint64_t id, A... a) { return vh::invoke<uint64_t>(id, a...); }
template <typename... A> void run(uint64_t id, A... a) { vh::invoke<void>(id, a...); }
uint64_t u(int64_t v) { return uint64_t(v); }

// ---- Weapons anywhere ----------------------------------------------------------------------
bool g_armed = false;

// ---- Police: criminal status (the tier the law faction knows you by) ---------------------------
constexpr uint64_t kLaw = 0x11CA4541;
constexpr uint32_t kTiers[7] = {0, 0xDCE6E966u, 0xB846A9F9u, 0x79899614u, 0x622EEB4Eu, 0x5D81EFFBu, 0x9326A70Cu};
int g_crimeIdx = 0;
bool g_crimeLock = false;
int tierOf(const Ped& p) {
    const uint32_t h = uint32_t(call(0x1DF6322485C715F2ull, p, kLaw, p, uint64_t(1)));
    for (int i = 0; i < 7; ++i) if (kTiers[i] == h) return i;
    return 0;
}
void setTier(const Ped& p, int n) {
    run(0xD2E370F78B14A944ull, p, kLaw, uint64_t(0), uint64_t(0));  // clear the standing
    if (n > 0) run(0xBB220F6518A9D70Eull, p, kLaw, p, uint64_t(kTiers[n % 7]), uint64_t(1), uint64_t(1), f(-1.0f), uint64_t(0));
}

// ---- Mission: auto-skip when you fail -------------------------------------------------------
// Down or arrested arms it for 30 s; once the screen has faded out, the fail screen's skip button
// (INPUT_GAME_MENU_OPTION) is pressed in pulses until the screen fades back in or the window ends.
bool g_autoSkip = false;
double g_failAt = 0;
bool g_faded = false;
bool g_failSpent = false;  // this time down had its window: not armed again until you're up and free
void failTick(const Ped& p) {
    const double now = util::now();
    const bool failing = b8(call(0x7736AFC7CCE82124ull, p, uint64_t(1))) || b8(call(0x9C3A7C8B37E7C516ull, p, uint64_t(1)));
    if (g_failAt != 0 && now - g_failAt > 30.0) { g_failAt = 0; g_faded = false; g_failSpent = true; }
    if (g_failAt == 0) {
        if (!failing) g_failSpent = false;
        else if (!g_failSpent) { g_failAt = now; util::log("extras: player down, auto-skip armed"); }
        return;
    }
    const bool fadedOut = b8(call(0x20D007B80AB8D37Full));
    if (!g_faded && fadedOut) g_faded = true;
    if (!g_faded) return;
    if (!fadedOut) { g_failAt = 0; g_faded = false; g_failSpent = true; return; }  // the screen came back: the fail screen is gone
    const int t = int((now - g_failAt) * 1000.0) % 1000;
    if (t % 500 < 200) run(0x045C4FA1175DA798ull, uint64_t(t < 500 ? 0 : 2), uint64_t(0xFBD7B3E6u), f(1.0f));
}

// ---- Vehicle: clean / filthy -------------------------------------------------------------------
bool g_clean = false;
const uint64_t kDirtLevels[4] = {0x116EA2F58A73CB9Full, 0x9B34CD75B2EA1B68ull, 0x5575CDEB38C8B5A0ull, 0x9042E078A5544F60ull};  // dirt, mud, interior, wet
void cleanCar(const Vehicle& v) {
    run(0x64F3F1110638A77Eull, v);  // all dirt
    run(0x28D1EA2EEAD34512ull, v);  // REMOVE_DECALS_FROM_VEHICLE
    for (uint64_t id : kDirtLevels) run(id, v, f(0.0f));
}
void filthyCar(const Vehicle& v) {
    for (uint64_t id : kDirtLevels) run(id, v, f(1.0f));
    const Vector3 at = ENTITY::GET_ENTITY_COORDS(v, FALSE);
    run(0xB9B374CC2F030170ull, v, at, f(10.0f), uint64_t(0));  // dirt around it
}

double g_nextSlow = 0;
}  // namespace

void tick(double) {
    const Ped p = game::me();
    if (!p.valid()) return;
    const uint64_t player = u(game::player());
    const Vehicle v = game::vehicle();
    const double now = util::now();
    const bool slow = now >= g_nextSlow;
    if (slow) g_nextSlow = now + 0.5;

    if (g_armed) {
        if (b8(call(0x1DCC2C16FEAFF6BFull, p, uint64_t(0)))) run(0xF3EC1BE581569450ull, p, uint64_t(0));
        run(0x2A060376D68F6D60ull, player, uint64_t(0));  // DISABLE_PLAYER_FIRING(player, false)
    }
    if (g_autoSkip) failTick(p);
    if (slow && g_crimeLock && tierOf(p) != g_crimeIdx) setTier(p, g_crimeIdx);
    if (v.a != 0 && g_clean && slow) cleanCar(v);
}

void reset() {
    g_armed = g_autoSkip = g_crimeLock = g_clean = g_faded = g_failSpent = false;
    g_failAt = 0;
}

bool criminalStatusLocked() { return g_crimeLock && g_crimeIdx > 0; }

void policeRows(ui::Menu& m) {
    std::vector<std::string> tiers = {"None"};
    for (int i = 1; i <= 6; ++i) tiers.push_back(util::fmt(i18n::tr(i == 1 ? "%d star" : "%d stars").c_str(), i));
    m.info("Criminal Status", "The tier the law knows you by, as the game reads it now.", [] { return util::fmt("%d", tierOf(game::me())); })
        .list("Set Criminal Status", &g_crimeIdx, tiers, "Sets the tier the law faction knows you by (suspect stars).",
              [] { setTier(game::me(), g_crimeIdx); util::notify("Criminal status %d (reads %d)", g_crimeIdx, tierOf(game::me())); }).exp()
        .toggle("Lock Criminal Status", &g_crimeLock, "Keeps the criminal status above, whatever you do.",
                [] { if (g_crimeLock) setTier(game::me(), g_crimeIdx); }).exp();
}

void weaponRows(ui::Menu& m) {
    m.toggle("Weapons Anywhere", &g_armed, "Lets you pick and fire weapons where the game normally blocks them.").exp();
}

void vehicleRows(ui::Menu& m) {
    m.toggle("Always Clean", &g_clean, "Keeps the vehicle you're in free of dirt, mud and decals.").exp()
        .action("Make It Filthy", "Covers the vehicle you're in with dirt and mud.", [] {
            const Vehicle v = game::vehicle();
            if (v.a == 0) return util::notify("Get in a vehicle first");
            if (g_clean) { g_clean = false; util::notify("Always Clean switched off"); }
            filthyCar(v);
            util::notify("As filthy as it gets");
        }).exp();
}

void missionRows(ui::Menu& m) {
    m.toggle("Auto-Skip When You Fail", &g_autoSkip, "When you're wasted or busted on a mission, presses the fail screen's "
             "skip option for you.").exp();
}

}  // namespace extras
