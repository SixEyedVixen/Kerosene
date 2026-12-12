// Kerosene - more teleports and weapon options (more_tpweap.cpp): mission objective, nearest road, nudges, auto-teleport
// to a new waypoint; remove all weapons, weapon wear, infinite ammo for every weapon, extra gun modes.
// Included at the end of kerosene.h: no includes of its own.
#pragma once

namespace more_tpweap {
void teleportRows(ui::Menu& m);  // Teleport: Mission Objective, Nearest Road, Nudge Forward / Up, Nudge Distance, Auto-Teleport to Waypoint
void weaponRows(ui::Menu& m);    // Weapons: Remove All Weapons, Clean Weapon in Hand, No Weapon Wear, Weapon Soot / Dirt / Rust
void ammoRows(ui::Menu& m);      // Weapons > Ammo: Infinite Ammo (All Weapons)
void gunModeRows(ui::Menu& m);   // Weapons > Bullets & Gun Modes: More Gun Modes, Leave Mission Characters Alone
void rows(ui::Menu& m);          // all of the above on one page (only when the per-page functions aren't used)
bool autoWaypointOn();          // Auto-Teleport to Waypoint is on (Nuke the Waypoint can't be used with it)
void tick(double now);           // UI fiber, every frame; does nothing when every option is off
void reset();                    // every option off, the game given back (Turn Everything Off, Unload)
}  // namespace more_tpweap
