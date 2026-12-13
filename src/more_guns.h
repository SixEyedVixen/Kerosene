// Kerosene - Weapon Tweaks (more_guns.cpp): Rapid Fire, No Bullet Spread, Gun Light / Laser, Cycle Ammo Type.
// Game memory and engine routines of build 1.0.2.1, each signature-checked before use.
// Included at the end of kerosene.h: no includes of its own.
#pragma once

namespace more_guns {
void rows(ui::Menu& m);   // Weapons > Bullets & Gun Modes: a "Weapon Tweaks" link to its own page
void tick(double now);    // UI fiber, every frame; does nothing when every option is off
void reset();             // every option off, every saved original written back (Turn Everything Off, Unload)
}  // namespace more_guns
