#include "core/field.hpp"
#include "core/game_details.hpp"

#include "fixtures.hpp"
#include "test_harness.hpp"

#include <cmath>
#include <string>

using namespace dscore;

TEST_CASE(parses_a_real_summary)
{
	const auto details = parse_summary(test_harness::read_fixture("mlb_summary.json"));
	REQUIRE(details.has_value());
	CHECK_EQ(details->home_id, std::string("30"));
	CHECK_EQ(details->away_id, std::string("8"));
	CHECK_EQ(details->away_stats.at("batting.hits"), std::string("8"));
	CHECK_EQ(details->home_stats.at("pitching.strikeouts"), std::string("10"));
	CHECK_EQ(details->away_stats.at("fielding.errors"), std::string("2"));
	REQUIRE(details->plays.size() == 516u);
	CHECK_EQ(details->win_probability.size(), 70u);
	CHECK_EQ(details->venue, std::string("Tropicana Field"));
	CHECK_EQ(details->city, std::string("St. Petersburg"));
	CHECK_EQ(details->attendance, 40489);

	const Play &first_pitch = details->plays[2];
	CHECK(first_pitch.kind == PlayKind::Pitch);
	CHECK(first_pitch.call == PitchCall::Foul);
	CHECK_EQ(first_pitch.pitch_type, std::string("Four-seam FB"));
	CHECK_EQ(first_pitch.velocity, 95);
	CHECK(first_pitch.has_pitch);
	CHECK_EQ(first_pitch.pitch_x, 138.0);
	CHECK(first_pitch.top);
	CHECK(first_pitch.batting == TeamSide::Away);

	int pitches = 0, results = 0, in_play = 0;
	for (const Play &play : details->plays) {
		pitches += play.kind == PlayKind::Pitch;
		results += play.kind == PlayKind::Result;
		in_play += play.has_hit;
		CHECK(!play.has_hit || (play.kind == PlayKind::Pitch && play.call == PitchCall::InPlay));
	}
	CHECK_EQ(pitches, 255);
	CHECK(results >= 70);
	CHECK(in_play > 40);
	// The feed's sequenceNumber repeats; each play's key is its place in the game.
	for (size_t i = 0; i < details->plays.size(); ++i)
		CHECK_EQ(details->plays[i].sequence, static_cast<int>(i));
	CHECK_EQ(details->win_probability_plays.size(), details->win_probability.size());
	CHECK_EQ(details->plays.back().home_score, 1);
	CHECK_EQ(details->plays.back().away_score, 4);
}

TEST_CASE(rejects_what_is_not_a_summary)
{
	CHECK(!parse_summary(""));
	CHECK(!parse_summary(R"({"code":404})"));
}

TEST_CASE(balls_in_play_land_where_they_went)
{
	Play home_plate;
	home_plate.hit_x = 125.42;
	home_plate.hit_y = 198.27;
	const FieldPoint at = hit_point(home_plate);
	CHECK(std::abs(at.x) < 1e-9 && std::abs(at.y) < 1e-9);
	Play center;
	center.hit_x = 125.42;
	center.hit_y = 38.27; // 160 units out
	CHECK(std::abs(hit_point(center).y - 400) < 1e-9);
	Play stands = center;
	stands.hit_y = -200; // far over the fence
	CHECK(std::hypot(hit_point(stands).x, hit_point(stands).y) <= 470 + 1e-9);

	const auto details = parse_summary(test_harness::read_fixture("mlb_summary.json"));
	REQUIRE(details.has_value());
	const auto balls = batted_balls(details->plays);
	REQUIRE(!balls.empty());
	CHECK_EQ(balls.front().recency, 0);
	CHECK(balls.front().play->sequence > balls.back().play->sequence);
	int hits = 0, outs = 0;
	for (const BattedBall &ball : balls) {
		CHECK(ball.at.y > -40); // in front of the plate, give or take a foul pop
		hits += is_hit(ball.play->outcome);
		outs += ball.play->outcome == Outcome::Out;
	}
	CHECK(hits >= 10); // 12 hits in the game, a couple without a place
	CHECK(outs > hits);
}

TEST_CASE(pitches_fall_in_or_out_of_the_zone)
{
	Play middle;
	middle.pitch_x = 115;
	middle.pitch_y = 172.5;
	const ZonePoint z = zone_point(middle);
	CHECK(std::abs(z.x) < 1e-9 && std::abs(z.y) < 1e-9);
	Play wide = middle;
	wide.pitch_x = 60;
	CHECK(zone_point(wide).x < -1);
}

TEST_CASE(the_last_plate_appearance)
{
	const auto details = parse_summary(test_harness::read_fixture("mlb_summary.json"));
	REQUIRE(details.has_value());
	const AtBat at_bat = current_at_bat(details->plays);
	CHECK(!at_bat.batter.empty());
	CHECK(!at_bat.pitcher.empty());
	CHECK(!at_bat.pitches.empty());
	CHECK(at_bat.result != nullptr); // the game is over: its last plate appearance ended
	CHECK_EQ(at_bat.inning, 9);
	CHECK(!at_bat.top);
	CHECK(at_bat.batting == TeamSide::Home);
	CHECK_EQ(at_bat.outs, 3);
}
