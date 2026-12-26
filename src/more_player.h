// Kerosene - more Player options (more_player.cpp): damage proofs, no fall damage, never drown, seatbelt, God Mode extras,
// damage multiplier, super strength, see-through, the game's own hiding, wetness, behaviour flags and targeting mode
// (Health & Abilities); fly, anti-gravity, low gravity and the game's sprint multiplier (Movement); the switch between
// Jason and Lucia (Jason & Lucia). Included at the end of kerosene.h: it uses ui::Menu and nothing else.
#pragma once

namespace more_player {
void rows(ui::Menu& m);          // Player > Health & Abilities (after Everyone Ignores You), with a link to Behaviour Flags
void movementRows(ui::Menu& m);  // Player > Movement (after Freeze Player): Fly, Fly Speed, Anti-Gravity, Low Gravity, Sprint Multiplier
void storyRows(ui::Menu& m);     // Player > Jason & Lucia (after Bring Other Protagonist): Switch to Jason / Lucia
void tick(double now);           // script fiber, every frame: nothing while every option is off
void reset();                    // every option off and what they changed given back (Turn Everything Off, Unload)
// Fly holds you in the air now (gravity off, velocity set every frame). For player.cpp: Super Jump and No Ragdoll's
// stuck-fall recovery should leave you alone while it does.
bool flying();
void dryOff();   // Wet Skin, Hair and Clothes off, and dry (Clean Up)
bool wetHeld();  // Wet Skin, Hair or Clothes keeps you wet now: Heal leaves that alone
}  // namespace more_player
