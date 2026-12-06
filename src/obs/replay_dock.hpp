// OBS adapter: the "Baseball · Replays" dock. It follows the game the linked sources
// show, lists how each plate appearance ended and drives the replay cursor the field,
// the strike zone, the play-by-play and the win probability read. UI thread.
#pragma once

namespace dscore::obs {

// From obs_module_load: adds the dock and its hotkeys.
void create_replay_dock();
// When OBS starts closing (OBS_FRONTEND_EVENT_EXIT): stops the dock's feeds and hotkeys
// while Qt and the services still exist.
void shutdown_replay_dock();

} // namespace dscore::obs
