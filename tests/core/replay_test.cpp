#include "core/game_details.hpp"
#include "core/replay.hpp"

#include "fixtures.hpp"
#include "test_harness.hpp"

#include <string>
#include <vector>

using namespace dscore;

namespace {

Play play(int sequence, PlayKind kind, Outcome outcome = Outcome::None, int runs = 0, int inning = 1, bool top = true)
{
	Play p;
	p.sequence = sequence;
	p.id = "p" + std::to_string(sequence);
	p.kind = kind;
	p.outcome = outcome;
	p.runs = runs;
	p.inning = inning;
	p.top = top;
	p.text = kind == PlayKind::Result ? "result " + std::to_string(sequence) : "pitch";
	return p;
}

// Pitch 5, single 10, pitch 15, strikeout 20, home run 30 (1 run), out 40, double 50 (2 runs).
std::vector<Play> game_plays()
{
	return {play(5, PlayKind::Pitch),
		play(10, PlayKind::Result, Outcome::Single),
		play(15, PlayKind::Pitch),
		play(20, PlayKind::Result, Outcome::Strikeout),
		play(30, PlayKind::Result, Outcome::HomeRun, 1, 1, false),
		play(40, PlayKind::Result, Outcome::Out, 0, 2, true),
		play(50, PlayKind::Result, Outcome::Double, 2, 2, true)};
}

} // namespace

TEST_CASE(the_filters_pick_their_family)
{
	const auto plays = game_plays();
	CHECK(replay_list(plays, ReplayFilter::All) == (std::vector<int>{10, 20, 30, 40, 50}));
	CHECK(replay_list(plays, ReplayFilter::Runs) == (std::vector<int>{30, 50}));
	CHECK(replay_list(plays, ReplayFilter::Hits) == (std::vector<int>{10, 30, 50}));
	CHECK(replay_list(plays, ReplayFilter::Strikeouts) == (std::vector<int>{20}));
}

TEST_CASE(the_buttons_go_back_and_forth)
{
	const auto plays = game_plays();
	const ReplayFilter all = ReplayFilter::All;
	CHECK_EQ(replay_step(plays, all, -1, ReplayStep::Previous), 50); // from live: the latest play
	CHECK_EQ(replay_step(plays, all, -1, ReplayStep::Repeat), 50);
	CHECK_EQ(replay_step(plays, all, -1, ReplayStep::Next), -1);
	CHECK_EQ(replay_step(plays, all, -1, ReplayStep::First), 10);
	CHECK_EQ(replay_step(plays, all, 30, ReplayStep::Previous), 20);
	CHECK_EQ(replay_step(plays, all, 30, ReplayStep::Next), 40);
	CHECK_EQ(replay_step(plays, all, 30, ReplayStep::Repeat), 30);
	CHECK_EQ(replay_step(plays, all, 10, ReplayStep::Previous), 10); // stays on the first
	CHECK_EQ(replay_step(plays, all, 50, ReplayStep::Next), -1);     // past the last: live
	CHECK_EQ(replay_step(plays, all, 30, ReplayStep::Live), -1);
}

TEST_CASE(a_play_the_filter_hides_still_has_neighbours)
{
	const auto plays = game_plays();
	// On the strikeout with "Runs": nothing before it stays put, the home run after it.
	CHECK_EQ(replay_step(plays, ReplayFilter::Runs, 20, ReplayStep::Next), 30);
	CHECK_EQ(replay_step(plays, ReplayFilter::Runs, 40, ReplayStep::Previous), 30);
	CHECK_EQ(replay_step(plays, ReplayFilter::Runs, 40, ReplayStep::Next), 50);
}

TEST_CASE(nothing_to_replay_stays_live)
{
	const std::vector<Play> none = {play(5, PlayKind::Pitch), play(6, PlayKind::InningStart)};
	CHECK_EQ(replay_step(none, ReplayFilter::All, -1, ReplayStep::Previous), -1);
	CHECK_EQ(replay_step(none, ReplayFilter::All, -1, ReplayStep::First), -1);
	CHECK_EQ(replay_step({}, ReplayFilter::Runs, -1, ReplayStep::Repeat), -1);
}

TEST_CASE(the_game_is_cut_right_after_the_play)
{
	GameDetails details;
	details.plays = game_plays();
	details.home_name = "Rays";
	for (const Play &p : details.plays) {
		details.win_probability.push_back(p.sequence / 100.0);
		details.win_probability_plays.push_back(p.id);
	}
	const GameDetails cut = details_until(details, 30);
	CHECK_EQ(cut.plays.size(), size_t(5));
	CHECK_EQ(cut.plays.back().sequence, 30);
	CHECK_EQ(cut.win_probability.size(), size_t(5));
	CHECK_EQ(cut.win_probability.back(), 0.30);
	CHECK_EQ(cut.home_name, std::string("Rays"));
	// An unknown play leaves the game whole.
	CHECK_EQ(details_until(details, 999).plays.size(), size_t(7));
}

TEST_CASE(points_that_name_no_play_stay_whole)
{
	GameDetails details;
	details.plays = game_plays();
	details.win_probability = {0.5, 0.6, 0.7};
	details.win_probability_plays = {"", "", ""};
	CHECK_EQ(details_until(details, 10).win_probability.size(), size_t(3));
}

TEST_CASE(a_real_game_is_cut_with_its_score_and_chance)
{
	const auto details = parse_summary(test_harness::read_fixture("mlb_summary.json"));
	REQUIRE(details.has_value());
	const std::vector<int> runs = replay_list(details->plays, ReplayFilter::Runs);
	REQUIRE(!runs.empty());
	const GameDetails cut = details_until(*details, runs.front());
	CHECK(cut.plays.size() < details->plays.size());
	CHECK(cut.win_probability.size() < details->win_probability.size());
	CHECK(!cut.win_probability.empty());
	CHECK(cut.plays.back().home_score + cut.plays.back().away_score >= 1);
}

TEST_CASE(positions_run_along_the_half_innings)
{
	const auto plays = game_plays();
	// Top of the 1st holds 5, 10, 15, 20: the strikeout is its last play.
	CHECK_NEAR(game_position(plays, 5), 0.125, 1e-9);
	CHECK_NEAR(game_position(plays, 20), 0.875, 1e-9);
	CHECK_NEAR(game_position(plays, 30), 1.5, 1e-9); // bottom of the 1st, alone
	CHECK_NEAR(game_position(plays, 40), 2.25, 1e-9);
	CHECK_EQ(game_position(plays, 999), -1.0);
}

TEST_CASE(a_new_run_is_spotted_once)
{
	RunReplayWatch watch;
	std::vector<Play> plays = game_plays();
	CHECK(!watch.update("g1", plays)); // learns the runs already in
	CHECK(!watch.update("g1", plays));
	plays.push_back(play(60, PlayKind::Result, Outcome::Out, 0, 3, true));
	CHECK(!watch.update("g1", plays));
	plays.push_back(play(70, PlayKind::Result, Outcome::Sacrifice, 1, 3, true));
	const auto run = watch.update("g1", plays);
	CHECK(run && *run == 70);
	CHECK(!watch.update("g1", plays));
	// Another game: learns again, no replay of its old runs.
	CHECK(!watch.update("g2", plays));
}

TEST_CASE(the_first_run_of_a_game_is_spotted)
{
	RunReplayWatch watch;
	std::vector<Play> plays = {play(10, PlayKind::Result, Outcome::Out)};
	CHECK(!watch.update("g1", plays));
	plays.push_back(play(20, PlayKind::Result, Outcome::HomeRun, 1));
	const auto run = watch.update("g1", plays);
	CHECK(run && *run == 20);
}

TEST_CASE(the_channel_bumps_the_revision_on_every_press)
{
	ReplayChannel channel;
	channel.show("g1", 30);
	const ReplayCursor a = channel.get();
	CHECK(a.replaying("g1"));
	CHECK(!a.replaying("g2"));
	channel.show("g1", 30); // "repeat"
	const ReplayCursor b = channel.get();
	CHECK(b.revision > a.revision);
	channel.set_options(2.0, false);
	const ReplayCursor c = channel.get();
	CHECK_EQ(c.revision, b.revision);
	CHECK_EQ(c.speed, 2.0);
	CHECK(!c.badge);
	channel.show("g1", -1);
	CHECK(!channel.get().replaying("g1"));
}
