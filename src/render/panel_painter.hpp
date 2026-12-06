// Render adapter: Qt only, no OBS. The baseball panels: the field with the balls in
// play, the strike zone with the pitches of the plate appearance, the play-by-play,
// the team stats, the line score, the win probability, the standings and the results
// of the day.
#pragma once

#include "core/field.hpp"

#include <QColor>
#include <QImage>
#include <QSize>
#include <QString>

#include <vector>

namespace dscore::render {

enum class PanelContent { Field, StrikeZone, Feed, Stats, Linescore, WinProbability, Table, Round };

// How the field is drawn: from above, or from the stands behind home plate.
enum class FieldView { TopDown, Perspective };

struct PanelTeam {
	QString name;
	QString abbreviation;
	QImage logo;
	QColor color; // always valid: the adapter picks a fallback
	QString score; // empty before the first pitch
};

// One ball in play on the field.
struct BallDot {
	FieldPoint at;
	bool home = true; // the team at bat
	Outcome outcome = Outcome::Out;
	char trajectory = 0;
	int recency = 0; // 0 = the latest
};

// One pitch in the strike zone.
struct PitchDot {
	ZonePoint at;
	PitchCall call = PitchCall::Other;
	int number = 0;
	QString type;  // "Recta de 4 costuras"
	QString speed; // "96 mph · 154 km/h"
	QString call_text; // "Strike tirándole"
};

// Where the game stands: bases, outs, the count and who faces whom.
struct Diamond {
	bool on_first = false, on_second = false, on_third = false;
	int outs = 0, balls = 0, strikes = 0;
	QString batter, pitcher;
	QString inning; // "▲ 5"
	bool known = false;
};

struct StatRow {
	QString label;
	QString home;
	QString away;
	double home_share = 0.5; // 0..1, the bar split
};

struct TableRow {
	QString rank;
	QString name;
	QImage logo;
	QString wins, losses, pct, games_behind, streak;
	bool highlighted = false;
};

struct FeedLine {
	QString clock; // "▲ 5"
	QString text;
	PlayKind kind = PlayKind::Other;
	Outcome outcome = Outcome::None;
	int side = 0;  // 1 home, -1 away, 0 neither
	int runs = 0;
};

struct RoundRow {
	QString home, away;
	QImage home_logo, away_logo;
	QString center; // "4 - 1" or "19:05"
	QString status; // "▲ 5", "FINAL", "HOY"
	bool live = false;
	bool highlighted = false;
};

// Everything one frame shows, texts already localized.
struct PanelView {
	PanelContent content = PanelContent::Field;
	bool has_data = false;
	QString message; // shown alone when !has_data

	PanelTeam home, away;
	QString status;
	bool live = false;
	// A play on replay from the dock: `status` reads "REPETICIÓN · ▲ 5" and is drawn in
	// amber; the field, the strike zone and the win probability show it as a badge.
	bool replay = false;
	double blink = 1.0;
	double pulse = 0.0; // 0..1, the latest mark's ring

	size_t rows = 0; // list panels: the rows the source is sized for

	// Field.
	FieldView field_view = FieldView::TopDown;
	std::vector<BallDot> balls;
	QString caption;     // "Doble · ▲ 6 · Chourio"
	QString latest_team;
	double ball_progress = 1.0; // the latest ball flying out of home plate (1: it has landed)
	std::vector<StatRow> strip; // 4 key stats under the field
	QString no_balls;
	QString board_text;
	Diamond diamond;
	QString outs_label, balls_label, strikes_label; // "OUT", "B", "S"

	// Strike zone.
	std::vector<PitchDot> pitches;
	QString zone_title; // "Rasmussen lanza a Chourio"
	QString at_bat_result; // the plate appearance's result, when it is over
	QString no_pitches;

	// Play-by-play.
	QString feed_title;
	std::vector<FeedLine> feed;

	// Stats.
	std::vector<StatRow> stats;

	// Line score.
	std::vector<QString> inning_names;
	std::vector<QString> home_innings, away_innings;
	QString runs_label, hits_label, errors_label; // "C", "H", "E"
	QString home_hits, away_hits, home_errors, away_errors;
	QString home_record, away_record;

	// Win probability (or the run difference when the feed has no probability).
	QString chance_title;
	std::vector<double> chance;
	std::vector<int> lead;
	size_t chance_span = 0; // a replay: the whole game's points, so the past keeps its place (0: as many as shown)
	QString home_chance, away_chance;

	// Table.
	QString table_title;
	std::vector<TableRow> table;
	QString table_header[5];

	// Round.
	QString round_title;
	std::vector<RoundRow> round;
};

QSize panel_natural_size(PanelContent content, size_t rows = 10);

// Paints one frame at `size` (the design is drawn at its natural size and scaled).
// Same threading rules as ScoreboardPainter.
QImage paint_panel(const PanelView &view, QSize size);

} // namespace dscore::render
