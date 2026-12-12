// Kerosene - Chaos (more_chaos.cpp): area destruction (kill everyone near, nuke the waypoint, explode nearby vehicles,
// meteor shower), physics (shockwave, black hole, anti-gravity traffic, launch cars and peds, jump-around), mass hands up,
// hostile and armed NPCs, story characters killable, spawned enemies, and guards that attack what you aim at.
//
// Only core.h types here (ui::Menu, engine::Handle): this header is included at the end of kerosene.h, and
// bodyguards.cpp (on the engine, no hook types) may include it for guardRows() and guardAimTarget().
#pragma once

namespace more_chaos {
void rows(ui::Menu& m);       // World: the "Chaos" link (creates the Chaos page on the first call)
void guardRows(ui::Menu& m);  // Bodyguards: Attack What You Aim At
// Attack What You Aim At on: the live ped you aim at now (free aim, lock-on or melee target, not a guard), seen within
// the last half second. False when the option is off or there is no such ped. Any fiber (reads a cached value).
bool guardAimTarget(engine::Handle* out);
void tick(double now);        // script fiber, every frame (does nothing while every option is off)
void reset();                 // Turn Everything Off / Unload: every option off, NPCs calmed, story characters protected
}  // namespace more_chaos
