// Kerosene - Object Spawner (more_props.cpp): props and objects in front of you, from a small catalog (plus your own
// Kerosene\props.txt), by model name or 0x key, or a copy of the object you aim at; attach the last one to you or your
// vehicle; delete the last one or all of them. Spawned objects are tracked, and Turn Everything Off / Unload delete them.
//
// Only core.h types here (ui::Menu): this header is included at the end of kerosene.h.
#pragma once

namespace more_props {
void rows(ui::Menu& m);  // Spawner: the "Object Spawner" link (creates its pages on the first call)
void tick(double now);   // script fiber, every frame: forgets spawned objects that are gone (twice a second)
void reset();            // Turn Everything Off / Unload: every object this spawner made is deleted
}  // namespace more_props
