// OBS adapter: the "Béisbol · Repeticiones" dock. It follows the game of the linked
// sources, lists its plays and moves the replay cursor every source reads. UI thread.
#pragma once

namespace dscore::obs {

// Adds the dock and its hotkeys. Call from obs_module_load.
void create_replay_dock();
// Stops its feeds and timers and sends the sources back to live. Call on OBS exit and
// from obs_module_unload (twice is fine).
void shutdown_replay_dock();

} // namespace dscore::obs
