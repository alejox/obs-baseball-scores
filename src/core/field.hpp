// Pure core: no OBS, no Qt. Places the balls in play on a drawing of the field, the
// pitches of the plate appearance in the strike zone, and reads where the game stands.
#pragma once

#include "core/game_details.hpp"

#include <string>
#include <vector>

namespace dscore {

// A point on the field in feet: x to the right of home plate (towards first base),
// y out towards center field.
struct FieldPoint {
	double x = 0;
	double y = 0;
};

// ESPN's batted-ball map: home plate at (125.4, 198.3), 2.5 ft per unit, y growing
// towards the plate.
FieldPoint hit_point(const Play &play);

struct BattedBall {
	const Play *play = nullptr;
	FieldPoint at;
	int recency = 0; // 0 = the latest ball in play
};

// Every ball in play with a place, newest first.
std::vector<BattedBall> batted_balls(const std::vector<Play> &plays);

// A pitch in the strike zone: x from -1 (left edge, as the catcher sees it) to 1 (right
// edge), y from -1 (top of the zone) to 1 (bottom). Pitches outside go beyond ±1.
struct ZonePoint {
	double x = 0;
	double y = 0;
};
ZonePoint zone_point(const Play &pitch);

// The plate appearance in progress, or the last one when the game is between them.
struct AtBat {
	std::string batter, pitcher; // full names
	std::vector<const Play *> pitches;
	const Play *result = nullptr; // set once it is over
	int balls = 0, strikes = 0, outs = 0;
	bool on_first = false, on_second = false, on_third = false;
	int inning = 0;
	bool top = true;
	TeamSide batting = TeamSide::Away;
};
AtBat current_at_bat(const std::vector<Play> &plays);

// The home lead after each play that changed the score, from 0 before the first pitch.
std::vector<int> lead_series(const std::vector<Play> &plays);

} // namespace dscore
