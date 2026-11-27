#include "core/espn.hpp"

#include "fixtures.hpp"
#include "test_harness.hpp"

#include <string>

using namespace dscore;

namespace {

// One live event in the scoreboard shape, with the fields the parser reads.
std::string live_board(const std::string &status_name, const std::string &state, const std::string &home_score,
		       const std::string &detail = "Top 5th")
{
	return R"({"leagues":[{"name":"Major League Baseball","logos":[{"href":"http://a.espncdn.com/l.png"}]}],
	"events":[{"id":"9","uid":"s:1~l:10~e:9","date":"2026-10-28T00:00Z","status":{"period":5,"type":{"name":")" +
	       status_name + R"(","state":")" + state + R"(","shortDetail":")" + detail + R"("}},
	"competitions":[{"situation":{"balls":2,"strikes":1,"outs":1,"onFirst":true,"onSecond":false,"onThird":true,
	   "batter":{"athlete":{"shortName":"A. Judge"}},"pitcher":{"athlete":{"displayName":"Gerrit Cole"}}},
	 "competitors":[
	  {"homeAway":"away","score":"3","hits":6,"errors":1,"linescores":[{"value":0},{"value":2},{"value":1},{"value":0}],
	   "records":[{"name":"overall","type":"total","summary":"98-64"}],
	   "team":{"id":"10","displayName":"New York Yankees","shortDisplayName":"Yankees","abbreviation":"NYY","logo":"https://a.espncdn.com/y.png","color":"132448"}},
	  {"homeAway":"home","score":")" +
	       home_score + R"(","team":{"id":"19","displayName":"Los Angeles Dodgers","abbreviation":"LAD","logos":[{"href":"https://a.espncdn.com/d.png"}]}}]}]}]})";
}

} // namespace

TEST_CASE(parses_a_real_day_scoreboard)
{
	const auto board = espn::parse_scoreboard(test_harness::read_fixture("mlb_day.json"));
	REQUIRE(board.has_value());
	CHECK_EQ(board->league_name, std::string("Major League Baseball"));
	REQUIRE(board->matches.size() == 1u);
	const Match &game = board->matches[0];
	CHECK_EQ(game.id, std::string("401908046"));
	CHECK_EQ(game.home.abbreviation, std::string("TB"));
	CHECK_EQ(game.away.abbreviation, std::string("MIL"));
	CHECK(game.state == MatchState::Finished);
	CHECK_EQ(game.home.score.value_or(-1), 1);
	CHECK_EQ(game.away.score.value_or(-1), 4);
	CHECK_EQ(game.home.hits.value_or(-1), 4);
	CHECK_EQ(game.away.errors.value_or(-1), 2);
	REQUIRE(game.away.linescores.size() == 9u);
	CHECK_EQ(game.away.linescores[5], 2);
	CHECK_EQ(game.home.linescores[8], 1);
	CHECK_EQ(game.away.record, std::string("103-59"));
	CHECK_EQ(game.league_id, std::string("10"));
	CHECK_EQ(game.period, 9);
	CHECK(!game.situation.has_value()); // over: no bases or count
}

TEST_CASE(reads_the_inning_and_the_situation)
{
	const auto board = espn::parse_scoreboard(live_board("STATUS_IN_PROGRESS", "in", "2"));
	REQUIRE(board && board->matches.size() == 1u);
	const Match &game = board->matches[0];
	CHECK_EQ(game.home.name, std::string("Los Angeles Dodgers"));
	CHECK_EQ(game.away.short_name, std::string("Yankees"));
	CHECK(game.state == MatchState::Live);
	CHECK_EQ(game.period, 5);
	CHECK(game.half == InningHalf::Top);
	REQUIRE(game.situation.has_value());
	CHECK_EQ(game.situation->balls, 2);
	CHECK_EQ(game.situation->strikes, 1);
	CHECK_EQ(game.situation->outs, 1);
	CHECK(game.situation->on_first);
	CHECK(!game.situation->on_second);
	CHECK(game.situation->on_third);
	CHECK_EQ(game.situation->batter, std::string("A. Judge"));
	CHECK_EQ(game.situation->pitcher, std::string("Gerrit Cole"));
	CHECK_EQ(game.away.hits.value_or(-1), 6);
	CHECK(!game.home.hits.has_value());
	// http logos are upgraded to https.
	CHECK_EQ(board->league_logo_url, std::string("https://a.espncdn.com/l.png"));

	const auto bottom = espn::parse_scoreboard(live_board("STATUS_IN_PROGRESS", "in", "2", "Bot 7th"));
	CHECK(bottom->matches[0].half == InningHalf::Bottom);
	CHECK(bottom->matches[0].state == MatchState::Live);
	// Between halves the game is still on, at a break.
	const auto middle = espn::parse_scoreboard(live_board("STATUS_IN_PROGRESS", "in", "2", "Mid 7th"));
	CHECK(middle->matches[0].half == InningHalf::Middle);
	CHECK(middle->matches[0].state == MatchState::HalfTime);
	CHECK(middle->matches[0].in_progress());
}

TEST_CASE(maps_the_status_names)
{
	auto state_of = [](const char *name, const char *state) {
		const auto board = espn::parse_scoreboard(live_board(name, state, "0"));
		return board->matches.at(0).state;
	};
	CHECK(state_of("STATUS_SCHEDULED", "pre") == MatchState::Scheduled);
	CHECK(state_of("STATUS_IN_PROGRESS", "in") == MatchState::Live);
	CHECK(state_of("STATUS_FINAL", "post") == MatchState::Finished);
	CHECK(state_of("STATUS_POSTPONED", "post") == MatchState::Postponed);
	CHECK(state_of("STATUS_RAIN_DELAY", "in") == MatchState::Interrupted);
	CHECK(state_of("STATUS_DELAYED", "in") == MatchState::Interrupted);
	CHECK(state_of("STATUS_DELAYED", "pre") == MatchState::Scheduled);
}

TEST_CASE(no_scores_before_kick_off)
{
	const auto board = espn::parse_scoreboard(live_board("STATUS_SCHEDULED", "pre", "0"));
	CHECK(!board->matches.at(0).home.score.has_value());
	CHECK(!board->matches.at(0).away.score.has_value());
}

TEST_CASE(rejects_what_is_not_a_scoreboard)
{
	CHECK(!espn::parse_scoreboard(""));
	CHECK(!espn::parse_scoreboard("not json"));
	CHECK(!espn::parse_scoreboard(R"({"code":400,"message":"Failed to get events endpoint."})"));
	const auto empty = espn::parse_scoreboard(R"({"events":[]})");
	REQUIRE(empty.has_value());
	CHECK(empty->matches.empty());
	// Broken events are skipped, not fatal.
	const auto partial = espn::parse_scoreboard(R"({"events":[{"id":"1"},{"competitions":[]}]})");
	REQUIRE(partial.has_value());
	CHECK(partial->matches.empty());
}

TEST_CASE(builds_the_urls)
{
	CHECK_EQ(espn::month_url("mlb", 2026, 10),
		 std::string("https://site.api.espn.com/apis/site/v2/sports/baseball/mlb/scoreboard?dates=202610&limit=1000"));
	CHECK_EQ(espn::day_url("college-baseball", "20260515"),
		 std::string("https://site.api.espn.com/apis/site/v2/sports/baseball/college-baseball/scoreboard?dates=20260515&limit=1000"));
}

TEST_CASE(candidate_days_start_with_the_us_eastern_date)
{
	// 01:00 UTC on the 7th is the evening of the 6th in New York.
	const auto late = espn::candidate_days(1794142800 - 36 * 3600); // 2026-11-07T01:00Z
	REQUIRE(late.size() == 2u);
	CHECK_EQ(late[0], std::string("20261106"));
	CHECK_EQ(late[1], std::string("20261107"));
	// An afternoon kick-off has a single candidate.
	const auto afternoon = espn::candidate_days(1794142800);
	REQUIRE(afternoon.size() == 1u);
	CHECK_EQ(afternoon[0], std::string("20261108"));
}
