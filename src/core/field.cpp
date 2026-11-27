#include "core/field.hpp"

#include <algorithm>
#include <cmath>

namespace dscore {

FieldPoint hit_point(const Play &play)
{
	FieldPoint at{(play.hit_x - 125.42) * 2.5, (198.27 - play.hit_y) * 2.5};
	// Nothing lands beyond the stands.
	const double distance = std::hypot(at.x, at.y);
	if (distance > 470) {
		at.x *= 470 / distance;
		at.y *= 470 / distance;
	}
	return at;
}

std::vector<BattedBall> batted_balls(const std::vector<Play> &plays)
{
	std::vector<BattedBall> out;
	int rank = 0;
	for (auto it = plays.rbegin(); it != plays.rend(); ++it) {
		if (it->kind != PlayKind::Pitch || it->call != PitchCall::InPlay || !it->has_hit)
			continue;
		out.push_back({&*it, hit_point(*it), rank++});
	}
	return out;
}

ZonePoint zone_point(const Play &pitch)
{
	// The zone's edges in ESPN's pitch map, from where called strikes land.
	constexpr double kLeft = 92, kRight = 138, kTop = 150, kBottom = 195;
	return {(pitch.pitch_x - (kLeft + kRight) / 2) / ((kRight - kLeft) / 2),
		(pitch.pitch_y - (kTop + kBottom) / 2) / ((kBottom - kTop) / 2)};
}

AtBat current_at_bat(const std::vector<Play> &plays)
{
	AtBat at_bat;
	// The latest plate appearance: from its "pitches to" line on.
	size_t start = plays.size();
	for (size_t i = plays.size(); i-- > 0;) {
		if (plays[i].kind == PlayKind::AtBatStart) {
			start = i;
			break;
		}
	}
	if (start == plays.size())
		return at_bat;
	const Play &head = plays[start];
	const size_t split = head.text.find(" pitches to ");
	if (split != std::string::npos) {
		at_bat.pitcher = head.text.substr(0, split);
		at_bat.batter = head.text.substr(split + 12);
	}
	at_bat.inning = head.inning;
	at_bat.top = head.top;
	at_bat.batting = head.batting;
	at_bat.outs = head.outs;
	at_bat.on_first = head.on_first;
	at_bat.on_second = head.on_second;
	at_bat.on_third = head.on_third;
	for (size_t i = start + 1; i < plays.size(); ++i) {
		const Play &play = plays[i];
		if (play.kind == PlayKind::AtBatStart || play.kind == PlayKind::InningStart)
			break;
		if (play.kind == PlayKind::Pitch) {
			at_bat.pitches.push_back(&play);
			at_bat.balls = play.balls;
			at_bat.strikes = play.strikes;
		}
		if (play.kind == PlayKind::Result) {
			if (!at_bat.result)
				at_bat.result = &play;
			at_bat.outs = play.outs;
			at_bat.on_first = play.on_first;
			at_bat.on_second = play.on_second;
			at_bat.on_third = play.on_third;
		}
	}
	return at_bat;
}

std::vector<int> lead_series(const std::vector<Play> &plays)
{
	std::vector<int> out{0};
	int last = 0;
	for (const Play &play : plays) {
		const int lead = play.home_score - play.away_score;
		if (lead != last) {
			out.push_back(lead);
			last = lead;
		}
	}
	return out;
}

} // namespace dscore
