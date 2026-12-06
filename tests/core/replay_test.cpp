#include "core/field.hpp"
#include "core/replay.hpp"

#include "fixtures.hpp"
#include "test_harness.hpp"

using namespace dscore;

namespace {

Play pitch(int sequence, const std::string &at_bat)
{
	Play p;
	p.sequence = sequence;
	p.kind = PlayKind::Pitch;
	p.at_bat = at_bat;
	p.id = "p" + std::to_string(sequence);
	return p;
}

Play result(int sequence, Outcome outcome, int runs = 0)
{
	Play p;
	p.sequence = sequence;
	p.kind = PlayKind::Result;
	p.outcome = outcome;
	p.runs = runs;
	p.text = "result " + std::to_string(sequence);
	p.id = "p" + std::to_string(sequence);
	return p;
}

// Pitch 1, strikeout 2, pitch 3, single 4, pitch 5, home run 6 (2 runs), sub 7, out 8.
std::vector<Play> game_plays()
{
	Play sub;
	sub.sequence = 7;
	sub.kind = PlayKind::Lineup;
	sub.text = "Smith pinch-hit for Jones.";
	return {pitch(1, "a"), result(2, Outcome::Strikeout), pitch(3, "b"), result(4, Outcome::Single),
		pitch(5, "c"), result(6, Outcome::HomeRun, 2), sub, result(8, Outcome::Out)};
}

} // namespace

TEST_CASE(the_filters_pick_their_family)
{
	const auto plays = game_plays();
	CHECK(replay_list(plays, ReplayFilter::All) == (std::vector<int>{2, 4, 6, 8}));
	CHECK(replay_list(plays, ReplayFilter::Runs) == (std::vector<int>{6}));
	CHECK(replay_list(plays, ReplayFilter::Hits) == (std::vector<int>{4, 6}));
	CHECK(replay_list(plays, ReplayFilter::Strikeouts) == (std::vector<int>{2}));
}

TEST_CASE(the_buttons_walk_the_list)
{
	const auto plays = game_plays();
	const ReplayFilter all = ReplayFilter::All;
	CHECK_EQ(replay_step(plays, all, -1, ReplayStep::Previous), 8); // from live: the latest
	CHECK_EQ(replay_step(plays, all, -1, ReplayStep::Repeat), 8);
	CHECK_EQ(replay_step(plays, all, -1, ReplayStep::Next), -1);
	CHECK_EQ(replay_step(plays, all, -1, ReplayStep::First), 2);
	CHECK_EQ(replay_step(plays, all, 4, ReplayStep::Previous), 2);
	CHECK_EQ(replay_step(plays, all, 4, ReplayStep::Next), 6);
	CHECK_EQ(replay_step(plays, all, 4, ReplayStep::Repeat), 4);
	CHECK_EQ(replay_step(plays, all, 2, ReplayStep::Previous), 2); // stays on the first
	CHECK_EQ(replay_step(plays, all, 8, ReplayStep::Next), -1);     // past the last: live
	CHECK_EQ(replay_step(plays, all, 4, ReplayStep::Live), -1);
}

TEST_CASE(a_play_the_filter_hides_still_has_neighbours)
{
	const auto plays = game_plays();
	CHECK_EQ(replay_step(plays, ReplayFilter::Runs, 8, ReplayStep::Previous), 6);
	CHECK_EQ(replay_step(plays, ReplayFilter::Runs, 8, ReplayStep::Next), -1);
	CHECK_EQ(replay_step(plays, ReplayFilter::Runs, 2, ReplayStep::Next), 6);
}

TEST_CASE(nothing_to_replay_stays_live)
{
	const std::vector<Play> none = {pitch(1, "a")};
	CHECK_EQ(replay_step(none, ReplayFilter::All, -1, ReplayStep::Previous), -1);
	CHECK_EQ(replay_step(none, ReplayFilter::All, -1, ReplayStep::First), -1);
	CHECK_EQ(replay_step({}, ReplayFilter::Runs, -1, ReplayStep::Repeat), -1);
}

TEST_CASE(the_game_is_cut_right_after_the_play)
{
	GameDetails details;
	details.plays = game_plays();
	details.win_probability = {0.5, 0.45, 0.6, 0.7, 0.8};
	details.win_probability_plays = {"p2", "p4", "p6", "p8", "unknown"};
	details.home_name = "Brewers";
	const GameDetails cut = details_until(details, 4);
	CHECK_EQ(cut.plays.size(), size_t(4));
	CHECK_EQ(cut.plays.back().sequence, 4);
	CHECK_EQ(cut.win_probability.size(), size_t(2));
	CHECK_EQ(cut.win_probability.back(), 0.45);
	CHECK_EQ(cut.home_name, std::string("Brewers"));
	// An unknown play leaves the game whole.
	CHECK_EQ(details_until(details, 999).plays.size(), size_t(8));
	CHECK_EQ(details_until(details, 999).win_probability.size(), size_t(5));
}

TEST_CASE(the_cut_shows_the_replayed_plate_appearance)
{
	Play start;
	start.sequence = 10;
	start.kind = PlayKind::AtBatStart;
	start.text = "Rasmussen pitches to Chourio";
	Play first = pitch(11, "x");
	first.balls = 1;
	Play second = pitch(12, "x");
	second.balls = 1;
	second.strikes = 1;
	Play end = result(13, Outcome::Double, 1);
	end.on_second = true;
	end.outs = 1;
	Play next;
	next.sequence = 14;
	next.kind = PlayKind::AtBatStart;
	next.text = "Rasmussen pitches to Yelich";
	GameDetails details;
	details.plays = {start, first, second, end, next, pitch(15, "y")};
	const AtBat at_bat = current_at_bat(details_until(details, 13).plays);
	CHECK_EQ(at_bat.batter, std::string("Chourio"));
	CHECK_EQ(at_bat.pitches.size(), size_t(2));
	CHECK(at_bat.result != nullptr);
	CHECK(at_bat.on_second);
}

TEST_CASE(a_new_run_is_spotted_once)
{
	RunReplayWatch watch;
	std::vector<Play> plays = game_plays();
	CHECK(!watch.update("g1", plays)); // learns the run at 6
	CHECK(!watch.update("g1", plays));
	plays.push_back(result(9, Outcome::Single));
	CHECK(!watch.update("g1", plays));
	plays.push_back(result(10, Outcome::Sacrifice, 1));
	const auto run = watch.update("g1", plays);
	CHECK(run && *run == 10);
	CHECK(!watch.update("g1", plays));
	// Another game: learns again, no replay of its old runs.
	CHECK(!watch.update("g2", plays));
}

TEST_CASE(the_first_run_of_a_game_is_spotted)
{
	RunReplayWatch watch;
	std::vector<Play> plays = {result(1, Outcome::Out)};
	CHECK(!watch.update("g1", plays));
	plays.push_back(result(2, Outcome::HomeRun, 1));
	const auto run = watch.update("g1", plays);
	CHECK(run && *run == 2);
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

TEST_CASE(the_real_summary_cuts_its_win_probability)
{
	const auto details = parse_summary(test_harness::read_fixture("mlb_summary.json"));
	CHECK(details.has_value());
	CHECK_EQ(details->win_probability.size(), details->win_probability_plays.size());
	const std::vector<int> results = replay_list(details->plays, ReplayFilter::All);
	CHECK(results.size() > 10);
	const GameDetails cut = details_until(*details, results[10]);
	CHECK(!cut.win_probability.empty());
	CHECK(cut.win_probability.size() < details->win_probability.size());
	CHECK(cut.plays.size() < details->plays.size());
}
