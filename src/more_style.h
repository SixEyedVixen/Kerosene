// Kerosene - style options (more_style.cpp): Walk Style (Player > Movement: any movement style your character's
// skeleton supports, through the game's own locomotion code) and the Mod Shop (Vehicle > Vehicle Modifications: every
// mod slot the car you're in accepts and the parts for each, fit any, Max Out, Put Back Original Parts).
// Game build 1.0.2.1 only (every engine routine is signature-checked first). Included at the end of kerosene.h: it uses
// ui::Menu and nothing else, so no includes here.
#pragma once

namespace more_style {
void rows(ui::Menu& m);          // Player > Movement, after more_player::movementRows: the Walk Style rows (= walkRows)
void walkRows(ui::Menu& m);      // the same rows
void modShopRows(ui::Menu& m);   // Vehicle > Vehicle Modifications (vcustom's afterPaint), after Police Siren: the Mod Shop link
void tick(double now);           // script fiber, every frame: the fit check; the walk style row follows the ped you control
void reset();                    // Turn Everything Off / Unload: the walk style back to the game's own (a ped you've left: when it's yours again)
}  // namespace more_style
