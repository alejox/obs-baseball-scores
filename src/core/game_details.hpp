// Pure core: no OBS, no Qt. What one game's ESPN summary holds beyond the score:
// every pitch (with its place in the zone, type and speed), every ball in play (with
// where it landed), the result of each plate appearance, team stats and the home
// team's win probability.
#pragma once

#include <map>
#include <optional>
#include <string>
#include <vector>

namespace dscore {

enum class TeamSide { Home, Away };

enum class PlayKind {
	Pitch,       // one pitch of a plate appearance
	Result,      // how the plate appearance (or a play on the bases) ended
	AtBatStart,  // "Pitcher pitches to Batter"
	InningStart, // "Top of the 5th inning"
	InningEnd,   // "Middle of the 5th inning"
	Lineup,      // a substitution
	Other,
};

enum class PitchCall { Ball, CalledStrike, SwingingStrike, Foul, InPlay, HitByPitch, Other };

// The result of a plate appearance, as the scoreboard of a broadcast tells it.
enum class Outcome { None, Single, Double, Triple, HomeRun, Walk, HitByPitch, Strikeout, Out, Error, Sacrifice, FieldersChoice };

struct Play {
	int sequence = 0;   // 1, 2, 3... in game order (unique within the game)
	std::string id;     // the feed's play id (the win probability points name it)
	PlayKind kind = PlayKind::Other;
	TeamSide batting = TeamSide::Away; // the team at bat
	int inning = 0;
	bool top = true;
	std::string text;   // the feed's sentence, in English
	std::string type;   // "Foul Ball", "Play Result", "Ground Out"
	std::string at_bat; // the plate appearance it belongs to

	PitchCall call = PitchCall::Other;
	int pitch_number = 0;   // in the plate appearance
	std::string pitch_type; // "Four-seam FB"
	int velocity = 0;       // mph
	bool has_pitch = false; // its place in the strike zone
	double pitch_x = 0, pitch_y = 0;

	bool has_hit = false;   // where a ball in play went
	double hit_x = 0, hit_y = 0;
	char trajectory = 0;    // 'G' ground ball, 'L' line drive, 'F' fly, 'P' pop-up, 'B' bunt
	Outcome outcome = Outcome::None;

	int balls = 0, strikes = 0, outs = 0; // the count and the outs after the play
	bool on_first = false, on_second = false, on_third = false;
	int runs = 0; // runs that scored on the play
	int home_score = 0, away_score = 0;
};

struct GameDetails {
	std::string home_id, away_id;
	std::string home_name, away_name;
	// Team stats by group and ESPN name ("batting.hits" -> "8", "pitching.strikeouts" -> "6").
	std::map<std::string, std::string> home_stats, away_stats;
	std::vector<Play> plays;             // in game order
	std::vector<double> win_probability; // the home team's chance after each play, 0..1; empty when none
	std::vector<std::string> win_probability_plays; // the play id of each point (same size; empty ids when unknown)
	std::string venue, city;
	int attendance = 0;
};

// Parses /apis/site/v2/sports/baseball/<league>/summary?event=<id>. nullopt for a body
// that is not a summary.
std::optional<GameDetails> parse_summary(const std::string &body);

std::string summary_url(const std::string &league, const std::string &event_id);

bool is_hit(Outcome outcome);
bool reaches_base(Outcome outcome);

} // namespace dscore
