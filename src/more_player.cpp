// Kerosene - more Player options.
//
// The methods (which native, with which arguments, how often) come from other GTA VI mods, named on each feature:
// worldsmith by worldsmithh (github.com/worldsmithh/WorldSmithTrainerVI, GPL-3.0-or-later), VImenu, palmline and
// GotTwoApples; see release/THIRD-PARTY.txt. This C++ is Kerosene's own. Nearly everything here is re-sent once a second
// (the game's scripts put these states back), applied at once when a row changes, and given back exactly when it's
// switched off or when you become another ped. Nothing runs while every option is off.
#include "kerosene.h"
#include "more_player.h"

#include <cmath>

namespace more_player {
namespace {

constexpr double kSlow = 1.0;  // the re-apply rhythm
double g_nextSlow = 0;
void soon() { g_nextSlow = 0; }  // a row changed: the next frame applies it

bool alive(const Ped& p) { return p.valid() && game::exists(p); }
float toRad(float v) { return game::rotIsDegrees() ? v * 0.01745329252f : v; }

// ---- Damage proofs ------------------------------------------------------------------------------------------------
// method: worldsmith by worldsmithh, core/src/toggles.rs: SET_ENTITY_PROOFS(ped, mask, FALSE), mask bullet 1, fire 2,
// explosion 4, re-sent every second; switching one off sends what's left (0 once none is left).
bool g_bulletProof = false, g_fireProof = false, g_blastProof = false;
int g_proofSent = 0;
Ped g_proofPed;
int proofMask() { return (g_bulletProof ? 1 : 0) | (g_fireProof ? 2 : 0) | (g_blastProof ? 4 : 0); }
void proofsTick(const Ped& p, bool slow) {
    const int want = proofMask();
    if (g_proofSent != 0 && g_proofPed != p) {  // another ped now: the one left behind gets its proofs back
        if (alive(g_proofPed)) ENTITY::SET_ENTITY_PROOFS(g_proofPed, 0, FALSE);
        g_proofSent = 0;
        g_proofPed = Ped{};
    }
    if (want == g_proofSent && (want == 0 || !slow)) return;
    if (p.valid()) ENTITY::SET_ENTITY_PROOFS(p, want, FALSE);
    g_proofSent = want;
    g_proofPed = want ? p : Ped{};
}

// ---- No fall damage -----------------------------------------------------------------------------------------------
// method: worldsmith by worldsmithh, core/src/toggles.rs: the player's defense modifier for damage type 10 (falls) at 0,
// and 0x904A2993EA9F3327 (worldsmith's SET_PED_FALL_DAMAGE_SCALE; ViceHook calls it SET_PED_EMISSIVE_SCALE) at -1, every
// second. Off: the scale back to 15 (worldsmith's default), then the modifier to 1.
constexpr int kFallDamage = 10;
bool g_noFall = false, g_fallOn = false;
Ped g_fallPed;
void fallOff() {
    if (alive(g_fallPed)) PED::SET_PED_EMISSIVE_SCALE(g_fallPed, 15.0f);
    PLAYER::_SET_PLAYER_DEFENSE_TYPE_MODIFIER(game::player(), kFallDamage, 1.0f);
    g_fallOn = false;
    g_fallPed = Ped{};
}
void fallTick(const Ped& p, bool slow) {
    if (g_fallOn && (!g_noFall || g_fallPed != p)) fallOff();
    if (!g_noFall || !p.valid() || (g_fallOn && !slow)) return;
    PLAYER::_SET_PLAYER_DEFENSE_TYPE_MODIFIER(game::player(), kFallDamage, 0.0f);
    PED::SET_PED_EMISSIVE_SCALE(p, -1.0f);  // by its hash: the fall damage scale (see above)
    g_fallOn = true;
    g_fallPed = p;
}

// ---- Ped config flags on you ---------------------------------------------------------------------------------------
// The flag as it was is read when it's first set on a ped and written back when the option goes off (or you become
// another ped). SET_PED_CONFIG_FLAG / GET_PED_CONFIG_FLAG, re-sent every second.
struct Flag {
    int id;
    bool value;  // what the option sets it to
    bool want = false, applied = false, orig = false;
    Ped ped;
};
void flagTick(Flag& f, const Ped& p, bool slow) {
    if (f.applied && (!f.want || f.ped != p)) {
        if (alive(f.ped)) PED::SET_PED_CONFIG_FLAG(f.ped, f.id, f.orig ? TRUE : FALSE);
        f.applied = false;
        f.ped = Ped{};
    }
    if (!f.want || !p.valid() || (f.applied && !slow)) return;
    if (!f.applied) {
        f.orig = PED::GET_PED_CONFIG_FLAG(p, f.id) != FALSE;
        f.applied = true;
        f.ped = p;
    }
    PED::SET_PED_CONFIG_FLAG(p, f.id, f.value ? TRUE : FALSE);
}

// Never drown. method: worldsmith by worldsmithh, core/src/toggles.rs (flag 211, drowns in water, off) and VImenu,
// src/sandbox.cpp (0xF646A4510EBC893F, infinite breath, for the player).
bool g_neverDrown = false;
Flag g_drownFlag{211, false};

// Seatbelt. method: worldsmith by worldsmithh, core/src/toggles.rs (flag 6, no exit through the windscreen, on; VISE's
// header agrees) and menyoo-dx12 (SET_PED_CAN_BE_KNOCKED_OFF_VEHICLE on the player: 1 never, 0 the game's default).
bool g_seatbelt = false;
Flag g_beltFlag{6, true};
bool g_knockSent = false;
Ped g_knockPed;
void knockTick(const Ped& p, bool slow) {
    if (g_knockSent && (!g_seatbelt || g_knockPed != p)) {
        if (alive(g_knockPed)) PED::SET_PED_CAN_BE_KNOCKED_OFF_VEHICLE(g_knockPed, 0);
        g_knockSent = false;
        g_knockPed = Ped{};
    }
    if (!g_seatbelt || !p.valid() || (g_knockSent && !slow)) return;
    PED::SET_PED_CAN_BE_KNOCKED_OFF_VEHICLE(p, 1);
    g_knockSent = true;
    g_knockPed = p;
}

// God Mode extras. method: VImenu, src/sandbox.cpp: with God Mode on, the player's own invincibility
// (0x7FB384F8DD8F14DF), infinite breath (0xF646A4510EBC893F) and the infinite stamina flag 540 too.
bool g_godExtras = false;
Flag g_staminaFlag{540, true};
bool godExtrasOn() { return g_godExtras && player::state().god; }

// Behaviour flags. method: GotTwoApples, src/menu.rs (the flag numbers and which way each is set); GTA V-era meanings,
// none confirmed in GTA VI yet.
struct FlagRow {
    const char* label;
    const char* desc;
    Flag f;
    bool on;
};
FlagRow g_flagRows[] = {
    {"No Auto-Holster", "You keep your weapon in your hands instead of putting it away by itself.", {108, true}, false},
    {"No Melee Knockout", "A punch or a kick can't knock you out.", {242, true}, false},
    {"Never Lose Your Hat", "Hats, glasses and other props stay on when you're hit, fall or ragdoll.", {310, false}, false},
    {"Stealth Stance", "You move in the crouched stealth stance.", {123, true}, false},
    {"Zero-G Ragdoll", "When you're knocked over you float as if there were no gravity.", {477, true}, false},
    {"No Witnesses", "People who see your crimes don't report them to the police.", {380, true}, false},
    {"Bulletproof in Vehicles", "Bullets can't hit you while you're inside a vehicle.", {216, false}, false},
};

// ---- Player-wide settings (by player index) ------------------------------------------------------------------------
bool g_breathSent = false, g_pInvSent = false;
void playerWideTick(bool slow) {
    const bool godX = godExtrasOn();
    const bool breath = g_neverDrown || godX;
    if (breath != g_breathSent || (breath && slow)) {
        PLAYER::_0xF646A4510EBC893F(game::player(), breath ? TRUE : FALSE);  // infinite breath
        g_breathSent = breath;
    }
    if (godX != g_pInvSent || (godX && slow)) {
        PLAYER::_0x7FB384F8DD8F14DF(game::player(), godX ? TRUE : FALSE);  // SET_PLAYER_INVINCIBLE
        g_pInvSent = godX;
    }
}

// ---- Damage multiplier ---------------------------------------------------------------------------------------------
// method: worldsmith by worldsmithh, core/src/toggles.rs damage(): the damage modifier (0x382010F8E2E729CB) for each of
// the 19 damage types set to x on you, every second; off sends 1. worldsmith's one-hit kill is the same at 100.
constexpr float kDamage[] = {1.f, 2.f, 3.f, 5.f, 10.f, 100.f};
constexpr int kDamageTypes = 19;
int g_dmgIdx = 0;
float g_dmgSent = 1.f;
Ped g_dmgPed;
void setDamage(const Ped& p, float x) {
    for (int t = 0; t < kDamageTypes; ++t) PED::_0x382010F8E2E729CB(p, t, x);
}
void damageTick(const Ped& p, bool slow) {
    g_dmgIdx = std::max(0, std::min(int(sizeof(kDamage) / sizeof(kDamage[0])) - 1, g_dmgIdx));
    const float want = kDamage[g_dmgIdx];
    if (g_dmgSent != 1.f && (want == 1.f || g_dmgPed != p)) {
        if (alive(g_dmgPed)) setDamage(g_dmgPed, 1.f);
        g_dmgSent = 1.f;
        g_dmgPed = Ped{};
    }
    if (want == 1.f || !p.valid() || (g_dmgSent == want && !slow)) return;
    setDamage(p, want);
    g_dmgSent = want;
    g_dmgPed = p;
}

// ---- Super strength ------------------------------------------------------------------------------------------------
// method: worldsmith by worldsmithh, core/src/toggles.rs strength(): every frame, your melee target; when its health
// drops between two frames and you're the one who hurt it, it's thrown away from you (18 m/s along the ground, 7 up)
// with its ragdoll allowed. Nothing of yours is changed.
bool g_strength = false;
Ped g_struck;
int g_struckHp = 0;
void strengthTick(const Ped& p) {
    const Ped t = PED::GET_MELEE_TARGET_FOR_PED(p);
    if (!t.valid() || !game::exists(t)) return;
    const int hp = ENTITY::GET_ENTITY_HEALTH(t);
    const bool hit = t == g_struck && hp < g_struckHp;
    g_struck = t;
    g_struckHp = hp;
    if (!hit || !ENTITY::HAS_ENTITY_BEEN_DAMAGED_BY_ENTITY(t, p, TRUE, TRUE)) return;
    const Vector3 a = game::coords(p), b = game::coords(t);
    const float dx = b.x - a.x, dy = b.y - a.y;
    const float n = std::max(0.01f, std::sqrt(dx * dx + dy * dy));
    const Vector3 v = game::vec(dx / n * 18.f, dy / n * 18.f, 7.f);
    PED::SET_PED_CAN_RAGDOLL(t, TRUE);
    ENTITY::SET_ENTITY_VELOCITY(t, v);
    ENTITY::APPLY_FORCE_TO_ENTITY_CENTER_OF_MASS(t, 1, v, FALSE, FALSE, TRUE, FALSE);
}

// ---- See-through ---------------------------------------------------------------------------------------------------
// method: worldsmith by worldsmithh, core/src/toggles.rs: SET_ENTITY_ALPHA(ped, 110, FALSE) every second; off:
// RESET_ENTITY_ALPHA. Left to Noclip while it runs (it sets its own transparency and puts it back).
bool g_seeThrough = false, g_alphaOn = false;
Ped g_alphaPed;
void alphaTick(const Ped& p, bool slow) {
    if (g_alphaOn && (!g_seeThrough || g_alphaPed != p)) {
        if (alive(g_alphaPed) && !noclip::active()) ENTITY::RESET_ENTITY_ALPHA(g_alphaPed);
        g_alphaOn = false;
        g_alphaPed = Ped{};
    }
    if (!g_seeThrough || !p.valid() || noclip::active() || (g_alphaOn && !slow)) return;
    ENTITY::SET_ENTITY_ALPHA(p, 110, FALSE);
    g_alphaOn = true;
    g_alphaPed = p;
}

// ---- Hide me (the game's way) ----------------------------------------------------------------------------------------
// method: worldsmith by worldsmithh, core/src/hide.rs: a state request of kind 3 (hidden) on the current player id
// (0x726FFB7950D1EB82), owned by a name of Kerosene's (0xD9EE36D7A7D55161); off: that request cleared (0xCCFB5B184D9361EA).
bool g_hide = false;
int g_hidePid = 0;
constexpr int kHiddenState = 3;
int hideOwner() { return int(util::joaat("kerosene_hide")); }
void hideTick(bool slow) {
    if (!g_hide && g_hidePid != 0) {
        _UNNAMED::_0xCCFB5B184D9361EA(g_hidePid, kHiddenState, hideOwner());  // CLEAR_STATE_REQUEST
        g_hidePid = 0;
    }
    if (!g_hide || !slow) return;
    const int pid = int(_UNNAMED::_0x726FFB7950D1EB82() & 0xFFFFFFFFu);  // GET_CURRENT_PLAYER_ID
    if (pid == 0 || pid == g_hidePid) return;
    if (g_hidePid != 0) _UNNAMED::_0xCCFB5B184D9361EA(g_hidePid, kHiddenState, hideOwner());  // another player id now
    g_hidePid = 0;
    PLAYER::_0xD9EE36D7A7D55161(pid, kHiddenState, hideOwner());  // ADD_STATE_REQUEST
    g_hidePid = pid;
}

// ---- Wetness -------------------------------------------------------------------------------------------------------
// method: worldsmith by worldsmithh, core/src/shape.rs set_wet(): unlock the wetness, wet the skin (wetness height 1) or
// dry it, set the fade target, amount, hair and outfit wetness, then lock it while any part is wet so it doesn't dry.
// Clean Up: VImenu, src/sandbox.cpp: CLEAR_PED_BLOOD_DAMAGE, then CLEAR_PED_WETNESS.
bool g_wetSkin = false, g_wetHair = false, g_wetClothes = false;
bool g_wetLocked = false;
Ped g_wetPed;
void wetPed(const Ped& p, bool skin, bool hair, bool clothes) {
    _UNNAMED::_0x1DE2344762D1AE35(p, FALSE);  // _SET_MESH_WETNESS_LOCKED
    if (skin) PED::SET_PED_WETNESS_HEIGHT(p, 1.0f);
    else PED::CLEAR_PED_WETNESS(p);
    PED::_0xFD9C071918446FC4(p, skin ? 1.f : 0.f);       // _SET_PED_WETNESS_FADE_TARGET
    PED::_SET_PED_WETNESS_AMOUNT(p, skin ? 1.f : 0.f);
    PED::_0x10128FD6A87EE4A5(p, hair ? 1.f : 0.f);       // _SET_PED_HAIR_WETNESS
    _UNNAMED::_0xF035151831499B64(p, clothes ? 1.f : 0.f);  // _SET_OUTFIT_WETNESS_LEVEL
    const bool any = skin || hair || clothes;
    if (any) _UNNAMED::_0x1DE2344762D1AE35(p, TRUE);
    g_wetLocked = any;
    g_wetPed = any ? p : Ped{};
}
void applyWet() {
    const Ped p = game::me();
    if (!alive(p)) return util::notify("No player character right now");
    if (g_wetLocked && g_wetPed != p && alive(g_wetPed)) wetPed(g_wetPed, false, false, false);
    wetPed(p, g_wetSkin, g_wetHair, g_wetClothes);
    util::log("more_player: wet skin %d hair %d clothes %d, level %.2f", g_wetSkin ? 1 : 0, g_wetHair ? 1 : 0,
              g_wetClothes ? 1 : 0, PED::_0x0D0B08D30A857C71(p));
}
bool wetHeldNow() { return g_wetLocked; }
void dryAll() {
    g_wetSkin = g_wetHair = g_wetClothes = false;
    if (g_wetLocked && alive(g_wetPed)) wetPed(g_wetPed, false, false, false);
    g_wetLocked = false;
    g_wetPed = Ped{};
}
void wetTick(const Ped& p) {
    if (g_wetLocked && g_wetPed != p) dryAll();  // another ped now: the one left behind dries normally again
}

// ---- Fly -----------------------------------------------------------------------------------------------------------
// method: worldsmith by worldsmithh, core/src/toggles.rs jetpack(): on foot, outside Noclip and vehicles, the ped's
// gravity and ragdoll off (re-sent every second) and its velocity set every frame from the keys along the camera
// (W / S along where it looks, A / D sideways, Space / Ctrl up and down, Shift x3); no key: you hover. Off: gravity back,
// and the ragdoll unless No Ragdoll keeps it off. The camera's rotation goes through Kerosene's own units (radians or
// degrees, as learnt).
bool g_fly = false;
float g_flySpeed = 12.f;
bool g_flyHeld = false;
Ped g_flyPed;
constexpr WORD kPadLeftThumb = 0x0040;
float stick(SHORT v) {
    const float f = float(v) / 32767.f;
    return std::fabs(f) < 0.2f ? 0.f : f;
}
// Not under Freeze Player either: W turned the frozen character to the camera every frame.
bool flyCan(const Ped& p) {
    return g_fly && p.valid() && !noclip::active() && !player::state().freeze && PED::IS_PED_ON_FOOT(p) &&
           !PED::IS_PED_DEAD_OR_DYING(p, TRUE);
}
void flyRelease() {
    if (alive(g_flyPed)) {
        PED::SET_PED_GRAVITY(g_flyPed, TRUE);
        if (!player::state().noRagdoll) PED::SET_PED_CAN_RAGDOLL(g_flyPed, TRUE);
    }
    g_flyHeld = false;
    g_flyPed = Ped{};
}
void flyTick(const Ped& p, bool can, bool slow) {
    if (g_flyHeld && (!can || g_flyPed != p)) flyRelease();
    if (!can) return;
    if (!g_flyHeld || slow) {
        PED::SET_PED_GRAVITY(p, FALSE);
        PED::SET_PED_CAN_RAGDOLL(p, FALSE);
        g_flyHeld = true;
        g_flyPed = p;
    }
    float fwd = 0.f, side = 0.f, up = 0.f;
    bool fast = false;
    if (!ui::textInputActive()) {
        fwd += (ui::keyDown('W') ? 1.f : 0.f) - (ui::keyDown('S') ? 1.f : 0.f);
        side += (ui::keyDown('D') ? 1.f : 0.f) - (ui::keyDown('A') ? 1.f : 0.f);
        up += (ui::keyDown(VK_SPACE) ? 1.f : 0.f) - (ui::keyDown(VK_CONTROL) ? 1.f : 0.f);
        fast = ui::keyDown(VK_SHIFT);
    }
    util::Pad pad;
    if (util::padState(&pad)) {
        fwd += stick(pad.ly);
        side += stick(pad.lx);
        up += float(pad.rightTrigger) / 255.f - float(pad.leftTrigger) / 255.f;
        fast = fast || (pad.buttons & kPadLeftThumb) != 0;
    }
    fwd = std::max(-1.f, std::min(1.f, fwd));
    side = std::max(-1.f, std::min(1.f, side));
    up = std::max(-1.f, std::min(1.f, up));
    const Vector3 rot = CAM::GET_GAMEPLAY_CAM_ROT(2);
    const float yaw = toRad(rot.z), pitch = toRad(rot.x);
    const float speed = std::max(1.f, std::min(60.f, g_flySpeed)) * (fast ? 3.f : 1.f);
    const float fx = -std::sin(yaw) * std::cos(pitch), fy = std::cos(yaw) * std::cos(pitch), fz = std::sin(pitch);
    const float rx = std::cos(yaw), ry = std::sin(yaw);
    if (fwd > 0.05f) ENTITY::SET_ENTITY_HEADING(p, yaw);
    ENTITY::SET_ENTITY_VELOCITY(p, game::vec(speed * (fx * fwd + rx * side), speed * (fy * fwd + ry * side), speed * (fz * fwd + up)));
}

// ---- Anti-gravity --------------------------------------------------------------------------------------------------
// method: VImenu, src/sandbox.cpp: every frame SET_ENTITY_HAS_GRAVITY(FALSE) on you and, in a vehicle, on it too with
// SET_VEHICLE_GRAVITY(FALSE); the ped or vehicle left behind (or everything, when it's switched off) gets gravity back.
bool g_antiGrav = false;
Ped g_agPed;
Vehicle g_agVeh;
void agReleasePed() {
    if (alive(g_agPed)) ENTITY::SET_ENTITY_HAS_GRAVITY(g_agPed, TRUE);
    g_agPed = Ped{};
}
void agReleaseVeh() {
    if (alive(g_agVeh)) { ENTITY::SET_ENTITY_HAS_GRAVITY(g_agVeh, TRUE); VEHICLE::SET_VEHICLE_GRAVITY(g_agVeh, TRUE); }
    g_agVeh = Vehicle{};
}
void antiGravTick(const Ped& p) {
    if (!g_antiGrav) {
        if (g_agPed.valid()) agReleasePed();
        if (g_agVeh.valid()) agReleaseVeh();
        return;
    }
    if (!p.valid()) return;
    if (g_agPed.valid() && g_agPed != p) agReleasePed();
    ENTITY::SET_ENTITY_HAS_GRAVITY(p, FALSE);
    g_agPed = p;
    const Vehicle v = game::vehicle();
    if (g_agVeh.valid() && g_agVeh != v) agReleaseVeh();
    if (v.valid() && game::exists(v)) {
        ENTITY::SET_ENTITY_HAS_GRAVITY(v, FALSE);
        VEHICLE::SET_VEHICLE_GRAVITY(v, FALSE);
        g_agVeh = v;
    }
}

// ---- Low gravity ---------------------------------------------------------------------------------------------------
// method: palmline, core/src/toggles.rs low_gravity(): on foot (not in a vehicle, Noclip or Fly), while jumping or
// falling the ped's gravity is on only one frame in three, so you fall about a third as fast; on the ground it's on.
// Off: SET_PED_GRAVITY(TRUE). IS_ENTITY_IN_AIR is asked too, since IS_PED_FALLING reads false in this build.
bool g_lowGrav = false, g_lowHeld = false;
Ped g_lowPed;
int g_airTicks = 0;
void lowGravTick(const Ped& p, bool flying) {
    const bool can = g_lowGrav && p.valid() && !flying && !noclip::active() && PED::IS_PED_ON_FOOT(p);
    if (g_lowHeld && (!can || g_lowPed != p)) {
        if (alive(g_lowPed) && !(flying && g_lowPed == p)) PED::SET_PED_GRAVITY(g_lowPed, TRUE);
        g_lowHeld = false;
        g_lowPed = Ped{};
        g_airTicks = 0;
    }
    if (!can) return;
    const bool air = PED::IS_PED_JUMPING(p) || PED::IS_PED_FALLING(p) || ENTITY::IS_ENTITY_IN_AIR(p);
    g_airTicks = air ? g_airTicks + 1 : 0;
    PED::SET_PED_GRAVITY(p, (!air || g_airTicks % 3 == 0) ? TRUE : FALSE);
    g_lowHeld = true;
    g_lowPed = p;
}

// ---- Sprint multiplier (the game's) --------------------------------------------------------------------------------
// method: VImenu, src/sandbox.cpp: every frame while above 1x the scripted player move-speed multiplier
// (0x80F03F9F84F9BF26) and SET_PED_MOVE_RATE_OVERRIDE, as the engine resets both each frame; off: the multiplier reset
// (0x4670BDA1B8A2937B) and the override back to 1. While Run Speed is above 1x the override is Run Speed's, so it's
// left alone.
float g_sprint = 1.f;
bool g_sprintSent = false;
Ped g_rateP;
void sprintTick(const Ped& p) {
    g_sprint = std::max(1.f, std::min(4.f, g_sprint));
    const bool want = g_sprint > 1.001f && p.valid();
    const bool runBoost = std::fabs(player::state().runSpeed - 1.f) > 0.001f;
    if (g_rateP.valid() && (!want || g_rateP != p || runBoost)) {
        if (alive(g_rateP) && !(runBoost && g_rateP == p)) PED::SET_PED_MOVE_RATE_OVERRIDE(g_rateP, 1.0f);
        g_rateP = Ped{};
    }
    if (!want) {
        if (g_sprintSent) { _UNNAMED::_0x4670BDA1B8A2937B(); g_sprintSent = false; }
        return;
    }
    TASK::_0x80F03F9F84F9BF26(g_sprint, TRUE);
    g_sprintSent = true;
    if (!runBoost) {
        PED::SET_PED_MOVE_RATE_OVERRIDE(p, std::min(g_sprint, 1.15f));  // the handler drops any rate above 1.15 (player.cpp, Run Speed)
        g_rateP = p;
    }
}

// ---- Targeting mode ------------------------------------------------------------------------------------------------
// method: VImenu, src/sandbox.cpp: SET_PLAYER_TARGETING_MODE(mode 0-3), once. ViceHook declares a second BOOL: FALSE.
int g_aimIdx = 0;

// ---- Everything at once ----------------------------------------------------------------------------------------------
bool anyFlagWanted() {
    for (const FlagRow& r : g_flagRows) if (r.on || r.f.applied) return true;
    return false;
}
bool busy() {
    return g_bulletProof || g_fireProof || g_blastProof || g_proofSent != 0 || g_noFall || g_fallOn || g_neverDrown ||
           g_drownFlag.applied || g_seatbelt || g_beltFlag.applied || g_knockSent || godExtrasOn() || g_staminaFlag.applied ||
           g_breathSent || g_pInvSent || g_dmgIdx != 0 || g_dmgSent != 1.f || g_strength || g_seeThrough || g_alphaOn ||
           g_hide || g_hidePid != 0 || g_wetLocked || g_fly || g_flyHeld || g_antiGrav || g_agPed.valid() ||
           g_agVeh.valid() || g_lowGrav || g_lowHeld || g_sprint > 1.001f || g_sprintSent || g_rateP.valid() || anyFlagWanted();
}

void sync(const Ped& p, bool slow) {
    proofsTick(p, slow);
    fallTick(p, slow);
    g_drownFlag.want = g_neverDrown;
    flagTick(g_drownFlag, p, slow);
    g_beltFlag.want = g_seatbelt;
    flagTick(g_beltFlag, p, slow);
    knockTick(p, slow);
    g_staminaFlag.want = godExtrasOn();
    flagTick(g_staminaFlag, p, slow);
    for (FlagRow& r : g_flagRows) {
        r.f.want = r.on;
        flagTick(r.f, p, slow);
    }
    playerWideTick(slow);
    damageTick(p, slow);
    alphaTick(p, slow);
    hideTick(slow);
    wetTick(p);
    const bool flying = flyCan(p);
    lowGravTick(p, flying);
    flyTick(p, flying, slow);
    antiGravTick(p);
    sprintTick(p);
}
}  // namespace

bool wetHeld() { return wetHeldNow(); }
bool flying() { return g_flyHeld; }

void tick(double now) {
    if (!busy()) return;
    const Ped p = game::me();
    if (!alive(p)) return;
    const bool slow = now >= g_nextSlow;
    if (slow) g_nextSlow = now + kSlow;
    sync(p, slow);
    if (g_strength) strengthTick(p);
}

void reset() {
    g_bulletProof = g_fireProof = g_blastProof = false;
    g_noFall = g_neverDrown = g_seatbelt = g_godExtras = g_strength = g_seeThrough = g_hide = false;
    g_fly = g_antiGrav = g_lowGrav = false;
    for (FlagRow& r : g_flagRows) r.on = false;
    g_dmgIdx = 0;
    g_sprint = 1.f;
    dryAll();
    const Ped p = game::me();
    sync(p, false);  // every option is off now: this gives back what each one set
    // What sync couldn't reach (no player ped right now): given back on whatever is still there.
    if (g_flyHeld) flyRelease();
    if (g_lowHeld) { if (alive(g_lowPed)) PED::SET_PED_GRAVITY(g_lowPed, TRUE); g_lowHeld = false; g_lowPed = Ped{}; }
    g_struck = Ped{};
}

void rows(ui::Menu& m) {
    // Behaviour Flags page: ped config flags on you, and the targeting mode.
    const int flagsM = ui::create("Behaviour Flags");
    ui::Menu& fm = ui::get(flagsM);
    for (FlagRow& r : g_flagRows)
        fm.toggle(r.label, &r.on, std::string(r.desc) + " " + i18n::tr("Sets one of the game's behaviour flags on you, and puts "
                  "it back as it was when switched off."), soon).exp();
    fm.list("Targeting Mode", &g_aimIdx, {"Assisted Aim (Full)", "Assisted Aim (Partial)", "Free Aim (Assisted)", "Free Aim"},
            "How much the game helps you aim. Pick one and press Enter to use it. The game's own aim setting can change it again.")
        .onEnter([] {
            g_aimIdx = std::max(0, std::min(3, g_aimIdx));
            PLAYER::SET_PLAYER_TARGETING_MODE(g_aimIdx, FALSE);
            util::notify("Targeting mode %d set", g_aimIdx);
        })
        .exp()
        .noSave();

    std::vector<std::string> dmg = {"Off"};
    for (size_t i = 1; i < sizeof(kDamage) / sizeof(kDamage[0]); ++i) dmg.push_back(util::fmt("%.0fx", kDamage[i]));
    m.toggle("Bulletproof", &g_bulletProof, "Bullets don't hurt you, without the rest of God Mode.", soon).exp()
        .toggle("Fireproof", &g_fireProof, "Fire and burning don't hurt you.", soon).exp()
        .toggle("Explosion-Proof", &g_blastProof, "Explosions don't hurt you (they can still knock you over: see No Ragdoll).", soon).exp()
        .toggle("No Fall Damage", &g_noFall, "Falls from any height don't hurt you.", soon).exp()
        .toggle("Never Drown", &g_neverDrown, "You can stay under water as long as you like: you never run out of breath.", soon).exp()
        .toggle("Seatbelt", &g_seatbelt, "You aren't thrown through the windscreen in a crash or knocked off a motorbike, quad or "
                "bicycle. A very hard crash can still throw you out.", soon).exp()
        .toggle("God Mode Extras", &g_godExtras, "While God Mode is on, also turns on the game's own player invincibility, "
                "infinite breath and infinite stamina.", soon).exp()
        .list("Damage Multiplier", &g_dmgIdx, dmg, "Your hits do this many times their damage: bullets, punches and kicks, "
              "explosions. 100x kills with one hit.", soon).exp()
        .toggle("Super Strength", &g_strength, "Your punches and kicks send people flying.").exp()
        .toggle("See-Through", &g_seeThrough, "Draws your character half transparent.", soon).exp()
        .toggle("Hide Me (Game's Way)", &g_hide, "Hides you the way the game hides the player itself (a different way from "
                "Invisible).", soon).exp()
        .toggle("Wet Skin", &g_wetSkin, "Your skin wet, as after a swim. Stays wet until you switch it off.", applyWet).exp().noSave()
        .toggle("Wet Hair", &g_wetHair, "Your hair wet. Stays wet until you switch it off.", applyWet).exp().noSave()
        .toggle("Wet Clothes", &g_wetClothes, "Your clothes soaked. Stay wet until you switch it off.", applyWet).exp().noSave()
        .info("Wetness", "How wet the game says you are now, from 0 (dry) to 1.", [] {
            const Ped p = game::me();
            return alive(p) ? util::fmt("%.2f", PED::_0x0D0B08D30A857C71(p)) : std::string("-");
        }).exp()
        .action("Clean Up", "Washes off blood and dries you.", [] {
            const Ped p = game::me();
            if (!alive(p)) return util::notify("No player character right now");
            PED::CLEAR_PED_BLOOD_DAMAGE(p);
            dryAll();
            PED::CLEAR_PED_WETNESS(p);
            util::notify("Cleaned up");
        }).exp()
        .link("Behaviour Flags", flagsM, "No auto-holster, no melee knockout, never lose your hat, "
              "stealth stance, zero-G ragdoll, no witnesses, bulletproof in vehicles, and the targeting mode.");
}

void movementRows(ui::Menu& m) {
    m.toggle("Fly", &g_fly, "Fly on foot: W / S along where the camera looks, A / D sideways, Space up, Ctrl down, Shift for "
             "three times the speed (pad: left stick, triggers, left stick click). With no key held you hover. Not in a "
             "vehicle or in Noclip.", soon).exp()
        .noSave()  // never flying by itself at a game start (Remember Options), as Noclip and Freeze Player
        .real("Fly Speed", &g_flySpeed, 4.f, 40.f, 2.f, "%.0f m/s", "How fast Fly moves you, in metres a second (Shift: three times that).").exp()
        .toggle("Anti-Gravity", &g_antiGrav, "You float, and so does the vehicle you're in: gravity is off for you and it only, "
                "not the world.", soon).exp()
        .noSave()  // a jump at a game start would carry you off into the sky
        .toggle("Low Gravity", &g_lowGrav, "On foot you fall about a third as fast, so jumps go higher and further. Only you, "
                "not the world.", soon).exp()
        .real("Sprint Multiplier", &g_sprint, 1.f, 4.f, 0.25f, "%.2fx", "The game's own move-speed multiplier for the player, "
              "from 1x (off) to 4x. A different way from Run Speed; both can be on.").exp();
}

void storyRows(ui::Menu& m) {
    // method: worldsmith by worldsmithh, core/src/swap.rs (switch_lead): control into the partner, who is brought beside
    // you. Kerosene's own game::switchLead does it (worker fiber).
    m.action("Switch to Jason / Lucia", "Takes control of the other one, right where you stand: Jason becomes Lucia or Lucia "
             "becomes Jason. Not in a vehicle or while the game is switching.", [] {
        const int l = game::lead();
        if (l < 0) return util::notify("You aren't Jason or Lucia right now");
        const bool toJason = l == 0;
        jobs::post("Switching character", [toJason] {
            std::string why;
            if (game::switchLead(toJason, &why)) util::notify(toJason ? "You're Jason now" : "You're Lucia now");
            else util::notify("Can't switch: %s", why.c_str());
        });
    })
        .val([] {
            static double s_next = 0;
            static std::string s_text;
            const double t = util::now();
            if (t >= s_next) {
                s_next = t + 1.0;
                const int l = game::lead();
                s_text = l == 1 ? i18n::tr("to Lucia") : l == 0 ? i18n::tr("to Jason") : std::string();
            }
            return s_text;
        })
        .exp();
}

}  // namespace more_player
