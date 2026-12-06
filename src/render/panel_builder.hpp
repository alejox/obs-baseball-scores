// Render adapter: Qt only, no OBS. Turns game data into a PanelView. The texts come
// in through PanelLabels so the OBS adapter can localize them.
#pragma once

#include "core/field.hpp"
#include "core/game_details.hpp"
#include "core/match.hpp"
#include "core/standings.hpp"
#include "render/panel_painter.hpp"

#include <QString>

#include <functional>
#include <optional>

namespace dscore::render {

struct PanelLabels {
	QString no_balls, no_pitches;
	// Outcomes for the latest ball's caption.
	QString single, double_, triple, home_run, out, error, sacrifice, fielders_choice;
	// Pitch calls.
	QString ball, called_strike, swinging_strike, foul, in_play, hit_by_pitch;
	QString outs, balls, strikes; // "OUT", "BOLAS", "STRIKES"
	QString average, hits, rbis, home_runs, walks, strikeouts, left_on_base, errors_stat; // stats
	QString table_header[5];
	QString chance_title, lead_title;
	QString runs_short, hits_short, errors_short; // "C", "H", "E"
	QString round_title;
	QString faces; // "%1 lanza a %2"
	bool spanish = true;
	// "▲ 5" for the top of the 5th.
	std::function<QString(int inning, bool top)> inning;
};

// Decoded images by URL (null while they download).
using ImageLookup = std::function<QImage(const std::string &url)>;

void fill_teams(PanelView &view, const Match &match, const ImageLookup &images);

// Bases, outs, count and who bats: from the scoreboard while live, else from the plays.
// `replay`: the game is cut at a replayed play, the plays alone tell where it stood.
void fill_diamond(PanelView &view, const Match &match, const GameDetails *details, const PanelLabels &labels,
		  bool replay = false);
void fill_field(PanelView &view, const GameDetails &details, const PanelLabels &labels);
void fill_strike_zone(PanelView &view, const GameDetails &details, const PanelLabels &labels);
void fill_feed(PanelView &view, const GameDetails &details, size_t rows, const PanelLabels &labels);
void fill_stats(PanelView &view, const GameDetails &details, const PanelLabels &labels);
void fill_linescore(PanelView &view, const Match &match, const PanelLabels &labels);
void fill_win_probability(PanelView &view, const GameDetails &details, const PanelLabels &labels);
void fill_table(PanelView &view, const StandingsGroup &group, const Match *match, size_t max_rows,
		const PanelLabels &labels, const ImageLookup &images);
void fill_round(PanelView &view, const Scoreboard &round, const Match *match, size_t rows, const QString &league_name,
		const std::function<QString(const Match &)> &status, const std::function<QString(const Match &)> &center,
		const PanelLabels &labels, const ImageLookup &images);

// "Four-seam FB" -> "Recta de 4 costuras" when Spanish.
QString pitch_name(const std::string &type, bool spanish);

} // namespace dscore::render
