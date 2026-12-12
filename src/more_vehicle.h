// Kerosene - more vehicle options (more_vehicle.cpp): Vehicle Controls (engine, lights, doors, hazards, neon, siren,
// opacity), getting into or bringing the nearest vehicle, Flip And Settle, Freeze In Place, Flying Car, Cruise Control,
// Hold Brake, Launch, No Dents or Fires, and two spawner options (aircraft in the air, alarm off).
// Included at the end of kerosene.h: no includes here.
#pragma once

namespace more_vehicle {
void rows(ui::Menu& m);             // Vehicle page, after extras::vehicleRows: the Vehicle Controls link and the rows on the page
void performanceRows(ui::Menu& m);  // Vehicle > Performance, after Stop: Cruise Control, Hold Brake, Launch
void protectionRows(ui::Menu& m);   // Vehicle > Protection & Repair, after Fix Tyres: No Dents or Fires
void spawnerRows(ui::Menu& m);      // Vehicle Spawner (its rebuild), after No Key Needed: Spawn Aircraft In The Air, Alarm Off
bool isAircraft(uint64_t key);      // a helicopter or plane model (Kerosene's list categories, and the aircraft filed elsewhere)
// The spawner, on the worker fiber, once the new vehicle is made (and you're seated when Spawn Inside is on): alarm off,
// and an aircraft put in the air with you in it (may WAIT a few frames).
void onSpawned(const Vehicle& v, bool aircraft);
void tick(double now);              // script fiber, every frame (nothing to do while every option is off)
void reset();                       // every option off, and what they changed given back (Turn Everything Off, Unload)
}  // namespace more_vehicle
