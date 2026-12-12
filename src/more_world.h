// Kerosene - more World options (more_world.cpp): the game's HUD, cutscene skip, camera shake, screen looks, ocean
// waves and flood, fireworks, trains / boats, aggressive traffic, the traffic cap, the game's own area clear, the
// clock's speed, the date, and the radio's next track. Included at the end of kerosene.h.
#pragma once

namespace more_world {
void rows(ui::Menu& m);            // World: Hide the Game's HUD, No Camera Shake, Screen Look, Ocean Waves, Flood, Firework Show
void populationRows(ui::Menu& m);  // World > Traffic & Peds: No Trains, No Boats, Aggressive Traffic, Lift the Traffic Cap
void clearRows(ui::Menu& m);       // World > Clear Area: Game's Own Clear (100 m)
void timeRows(ui::Menu& m);        // Time & Weather: Game Hour Lasts, the date (Day, Month, Year, Set Date, Old Date)
void missionRows(ui::Menu& m);     // Mission: Skip Cutscenes
void vehicleRows(ui::Menu& m);     // Vehicle Options: Radio: Next Track
void tick(double now);             // script fiber, every frame
void reset();                      // every option off and what it changed given back (Turn Everything Off, Unload)
}  // namespace more_world
