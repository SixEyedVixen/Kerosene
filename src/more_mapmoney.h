// Kerosene - map and money options that work on the game's memory (more_mapmoney.cpp): set or clear the map waypoint,
// teleport to the nearest map blip, and lift the $20,000 cash-on-hand cap. Game build 1.0.2.1 only (signature-checked).
// Included at the end of kerosene.h: no includes of its own.
#pragma once

namespace more_mapmoney {
void waypointRows(ui::Menu& m);  // Teleport: Set Waypoint Ahead / at Coordinates / at Place / on a Saved Location, Clear Waypoint, Teleport to Nearest Map Blip
void cashRows(ui::Menu& m);      // Cash & Bank: Lift the $20,000 Cash Cap
void rows(ui::Menu& m);          // all of the above on one page (only when the per-page functions aren't used)
bool cashCapLifted();            // the cash cap is raised right now (wallet.cpp then stops cutting cash at $20,000)
void tick(double now);           // UI fiber, every frame; does nothing when every option is off
void reset();                    // every option off, the game given back (Turn Everything Off, Unload): the cap back to $20,000
}  // namespace more_mapmoney
