#include "core/game_details.hpp"

#include "core/espn.hpp"

#include <json.hpp>

#include <cstdlib>
#include <unordered_map>

namespace dscore {
namespace {

using nlohmann::json;

const json &child(const json &object, const char *key)
{
	static const json empty;
	if (!object.is_object())
		return empty;
	const auto it = object.find(key);
	return it == object.end() ? empty : *it;
}

std::string str(const json &object, const char *key)
{
	const json &value = child(object, key);
	if (value.is_string())
		return value.get<std::string>();
	if (value.is_number_integer())
		return std::to_string(value.get<long long>());
	return {};
}

int integer(const json &object, const char *key)
{
	const json &value = child(object, key);
	if (value.is_number())
		return static_cast<int>(value.get<double>());
	if (value.is_string())
		return std::atoi(value.get<std::string>().c_str());
	return 0;
}

bool contains(const std::string &text, const char *what)
{
	return text.find(what) != std::string::npos;
}

PitchCall pitch_call(const std::string &type)
{
	if (contains(type, "Hit By Pitch"))
		return PitchCall::HitByPitch;
	if (contains(type, "Foul") && !contains(type, "Foul Out"))
		return PitchCall::Foul;
	if (contains(type, "Strike Looking") || contains(type, "Called Strike"))
		return PitchCall::CalledStrike;
	if (contains(type, "Strike Swinging") || contains(type, "Swinging Strike"))
		return PitchCall::SwingingStrike;
	if (type.rfind("Ball", 0) == 0 || contains(type, "Intentional Ball") || contains(type, "Pitchout"))
		return PitchCall::Ball;
	if (type.rfind("Strike", 0) == 0)
		return PitchCall::CalledStrike;
	return PitchCall::InPlay;
}

// From ESPN's result type ("single", "home-run", "strike-swinging"...), or the sentence.
Outcome outcome_of(const std::string &kind, const std::string &text)
{
	if (kind == "single" || kind == "bunt-single" || contains(text, "singled") || contains(text, "infield single"))
		return Outcome::Single;
	if (kind == "double" || kind == "ground-rule-double" || contains(text, "doubled to") || contains(text, "ground rule double"))
		return Outcome::Double;
	if (kind == "triple" || contains(text, "tripled"))
		return Outcome::Triple;
	if (kind == "home-run" || contains(text, "homered"))
		return Outcome::HomeRun;
	if (contains(text, "struck out"))
		return Outcome::Strikeout;
	if (contains(text, "walked"))
		return Outcome::Walk;
	if (kind == "hit-by-pitch" || contains(text, "hit by pitch"))
		return Outcome::HitByPitch;
	if (contains(kind, "error") || contains(text, "reached on error") || contains(text, " on error") ||
	    contains(text, "on throwing error") || contains(text, "on fielding error"))
		return Outcome::Error;
	if (contains(kind, "sacrifice") || contains(text, "sacrifice"))
		return Outcome::Sacrifice;
	if (contains(kind, "fielders-choice") || contains(text, "fielder's choice"))
		return Outcome::FieldersChoice;
	if (contains(text, " out ") || contains(text, "out to") || contains(text, "double play") || contains(text, "out at") ||
	    contains(kind, "-out"))
		return Outcome::Out;
	return Outcome::None;
}

void read_team_stats(const json &groups, std::map<std::string, std::string> &out)
{
	if (!groups.is_array())
		return;
	for (const json &group : groups) {
		const std::string prefix = str(group, "name") + ".";
		const json &stats = child(group, "stats");
		if (!stats.is_array())
			continue;
		for (const json &stat : stats) {
			const std::string name = str(stat, "name");
			if (!name.empty())
				out[prefix + name] = str(stat, "displayValue");
		}
	}
}

} // namespace

bool is_hit(Outcome outcome)
{
	return outcome == Outcome::Single || outcome == Outcome::Double || outcome == Outcome::Triple ||
	       outcome == Outcome::HomeRun;
}

bool reaches_base(Outcome outcome)
{
	return is_hit(outcome) || outcome == Outcome::Walk || outcome == Outcome::HitByPitch || outcome == Outcome::Error;
}

std::optional<GameDetails> parse_summary(const std::string &body)
{
	const json root = json::parse(body, nullptr, false);
	if (root.is_discarded() || !root.is_object())
		return std::nullopt;
	const json &competitions = child(child(root, "header"), "competitions");
	if (!competitions.is_array() || competitions.empty())
		return std::nullopt;

	GameDetails details;
	const json &competitors = child(competitions.front(), "competitors");
	if (competitors.is_array()) {
		for (const json &competitor : competitors) {
			const json &team = child(competitor, "team");
			const bool home = str(competitor, "homeAway") == "home";
			(home ? details.home_id : details.away_id) = str(team, "id");
			(home ? details.home_name : details.away_name) = str(team, "displayName");
		}
	}
	const json &box_teams = child(child(root, "boxscore"), "teams");
	if (box_teams.is_array()) {
		for (const json &entry : box_teams) {
			const std::string id = str(child(entry, "team"), "id");
			if (id == details.home_id)
				read_team_stats(child(entry, "statistics"), details.home_stats);
			else if (id == details.away_id)
				read_team_stats(child(entry, "statistics"), details.away_stats);
		}
	}

	const json &plays = child(root, "plays");
	if (plays.is_array()) {
		for (const json &entry : plays) {
			Play play;
			// The feed's "sequenceNumber" starts again with every plate appearance: the
			// place in the game is what tells the plays apart.
			play.sequence = static_cast<int>(details.plays.size()) + 1;
			play.id = str(entry, "id");
			play.text = str(entry, "text");
			play.type = str(child(entry, "type"), "text");
			play.at_bat = str(entry, "atBatId");
			const json &period = child(entry, "period");
			play.inning = integer(period, "number");
			play.top = str(period, "type") != "Bottom";
			play.batting = play.top ? TeamSide::Away : TeamSide::Home;
			const std::string summary = str(entry, "summaryType");
			if (play.type == "Start Inning")
				play.kind = PlayKind::InningStart;
			else if (play.type == "End Inning")
				play.kind = PlayKind::InningEnd;
			else if (play.type == "Start Batter/Pitcher")
				play.kind = PlayKind::AtBatStart;
			else if (summary == "P")
				play.kind = PlayKind::Pitch;
			else if (play.type == "Play Result" || summary == "N")
				play.kind = PlayKind::Result;
			else if (contains(str(child(entry, "alternativeType"), "type"), "lineup"))
				play.kind = PlayKind::Lineup;
			if (play.kind == PlayKind::Pitch) {
				play.call = pitch_call(play.type);
				play.pitch_number = integer(entry, "atBatPitchNumber");
				play.pitch_type = str(child(entry, "pitchType"), "text");
				play.velocity = integer(entry, "pitchVelocity");
				const json &at = child(entry, "pitchCoordinate");
				if (child(at, "x").is_number() && child(at, "y").is_number()) {
					play.has_pitch = true;
					play.pitch_x = child(at, "x").get<double>();
					play.pitch_y = child(at, "y").get<double>();
				}
			}
			if (play.kind == PlayKind::Result)
				play.outcome = outcome_of(str(child(entry, "alternativeType"), "type"), play.text);
			// Balls in play: the pitch that was hit carries where it went.
			if (play.kind == PlayKind::Pitch && play.call == PitchCall::InPlay) {
				const json &hit = child(entry, "hitCoordinate");
				if (child(hit, "x").is_number() && child(hit, "y").is_number()) {
					play.has_hit = true;
					play.hit_x = child(hit, "x").get<double>();
					play.hit_y = child(hit, "y").get<double>();
				}
				const std::string trajectory = str(entry, "trajectory");
				play.trajectory = trajectory.empty() ? 0 : trajectory[0];
			}
			const json &count = child(entry, "resultCount");
			play.balls = std::min(integer(count, "balls"), 4);
			play.strikes = std::min(integer(count, "strikes"), 3);
			play.outs = integer(entry, "outs");
			play.on_first = child(entry, "onFirst").is_object();
			play.on_second = child(entry, "onSecond").is_object();
			play.on_third = child(entry, "onThird").is_object();
			play.runs = integer(entry, "scoreValue");
			play.home_score = integer(entry, "homeScore");
			play.away_score = integer(entry, "awayScore");
			details.plays.push_back(std::move(play));
		}
	}
	// A ball in play takes the outcome of its plate appearance.
	std::unordered_map<std::string, Outcome> results;
	for (const Play &play : details.plays) {
		if (play.kind == PlayKind::Result && play.outcome != Outcome::None && !results.count(play.at_bat))
			results[play.at_bat] = play.outcome;
	}
	for (Play &play : details.plays) {
		if (play.kind == PlayKind::Pitch && play.call == PitchCall::InPlay) {
			const auto it = results.find(play.at_bat);
			play.outcome = it == results.end() ? Outcome::Out : it->second;
		}
	}

	const json &chances = child(root, "winprobability");
	if (chances.is_array()) {
		for (const json &point : chances) {
			const json &home = child(point, "homeWinPercentage");
			if (home.is_number()) {
				details.win_probability.push_back(home.get<double>());
				details.win_probability_plays.push_back(str(point, "playId"));
			}
		}
	}
	const json &info = child(root, "gameInfo");
	const json &venue = child(info, "venue");
	details.venue = str(venue, "fullName");
	details.city = str(child(venue, "address"), "city");
	details.attendance = integer(info, "attendance");
	return details;
}

std::string summary_url(const std::string &league, const std::string &event_id)
{
	return std::string(espn::kApiBase) + league + "/summary?event=" + event_id;
}

} // namespace dscore
