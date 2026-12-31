# V6.8.1 verification

The original V6.8.1 release compiled both Riptide and CompanionParts successfully. The main build retained one existing float-to-integer warning in `sandbox.cpp`. No in-game verification was performed for this release by the publishing assistant.

Offline validation covered these behaviors.

* Carry contact detection during approach, hovering, moving vehicle contact, repeated overlap, independent player/captive sweeps, and wall occlusion.
* A 120-frame stationary carry refreshed local candidate lists ten times and applied no impulse to an adjacent stationary pedestrian.
* Temporary pose measurement failure retained captive positioning.
* Cancellation, protection restoration, throw impacts, and shockwave exclusions.
* Ground-press geometry at 24, 60, and 120 simulation steps per second for a stand-in rig and a rig using measurements from the provided game log. Stable hip heights were approximately 0.47 m and 0.52 m. Knee flexion was approximately 99 to 103 degrees. Recovery began after approximately 0.86 seconds.
* High-speed downward-contact gating, cape turn/stop behavior, outfit transitions, character selection, resource bindings, and material coordinates.
* The caped and cape-free player costumes each remapped 10,556 shoulder vertices and 552 shoe vertices. Other geometry and squad variant UVs remained unchanged.

These simulation results do not measure actual FPS and do not verify that the engine will retain every contacted actor in every gameplay scene. In-game reproduction reports are useful contributions.

Publication packaging adds default Riptide resources to the original Aegis full tree. Every archived entry is compared to its staged source with SHA-256. The published archive is a complete package, not an update archive.
