#include "render/panel_builder.hpp"

#include "core/narration.hpp"

#include <QLocale>

#include <algorithm>
#include <cmath>

namespace dscore::render {
namespace {

QColor color_of(const Team &team, QColor fallback)
{
	if (!team.color)
		return fallback;
	const uint32_t rgb = *team.color;
	return QColor((rgb >> 16) & 0xFF, (rgb >> 8) & 0xFF, rgb & 0xFF);
}

int color_distance(const QColor &a, const QColor &b)
{
	const int dr = a.red() - b.red(), dg = a.green() - b.green(), db = a.blue() - b.blue();
	return static_cast<int>(std::sqrt(static_cast<double>(dr * dr + dg * dg + db * db)));
}

// Two teams in similar colors would be unreadable on the pitch: the away side then
// wears its alternate color, or a light neutral when that clashes too.
QColor distinct_away(const QColor &home, const QColor &away, const std::optional<uint32_t> &alternate)
{
	constexpr int kMinDistance = 120;
	if (color_distance(home, away) >= kMinDistance)
		return away;
	if (alternate) {
		const QColor alt((*alternate >> 16) & 0xFF, (*alternate >> 8) & 0xFF, *alternate & 0xFF);
		if (color_distance(home, alt) >= kMinDistance)
			return alt;
	}
	return color_distance(home, QColor(236, 240, 245)) >= kMinDistance ? QColor(236, 240, 245) : QColor(17, 24, 39);
}

QString stat_text(const std::map<std::string, std::string> &stats, const char *name)
{
	const auto it = stats.find(name);
	return it == stats.end() ? QString() : QString::fromStdString(it->second);
}

double stat_number(const std::map<std::string, std::string> &stats, const char *name)
{
	const QString value = stat_text(stats, name);
	return value.isEmpty() ? 0 : value.section(QLatin1Char('-'), 0, 0).toDouble();
}


StatRow make_row(const QString &label, const QString &home, const QString &away, double hv, double av)
{
	StatRow row;
	row.label = label;
	row.home = home;
	row.away = away;
	row.home_share = hv + av > 0 ? hv / (hv + av) : 0.5;
	return row;
}

// "D. Rasmussen" from "Drew Rasmussen".
QString short_name(const std::string &name)
{
	const QString full = QString::fromStdString(name).trimmed();
	const qsizetype space = full.indexOf(QLatin1Char(' '));
	if (space <= 0)
		return full;
	return full.left(1) + QStringLiteral(". ") + full.mid(space + 1);
}

// The batter's last name in a result: the words before the verb.
QString batter_of(const std::string &text)
{
	const QString t = QString::fromStdString(text);
	static const char *verbs[] = {" singled", " doubled", " tripled", " homered", " grounded", " flied", " lined",
				      " popped", " fouled", " reached", " hit ", " struck", " walked", " bunted"};
	qsizetype cut = -1;
	for (const char *verb : verbs) {
		const qsizetype at = t.indexOf(QString::fromLatin1(verb));
		if (at > 0 && (cut < 0 || at < cut))
			cut = at;
	}
	return cut > 0 ? t.left(cut) : QString();
}

QString outcome_text(Outcome outcome, const PanelLabels &l)
{
	switch (outcome) {
	case Outcome::Single:
		return l.single;
	case Outcome::Double:
		return l.double_;
	case Outcome::Triple:
		return l.triple;
	case Outcome::HomeRun:
		return l.home_run;
	case Outcome::Error:
		return l.error;
	case Outcome::Sacrifice:
		return l.sacrifice;
	case Outcome::FieldersChoice:
		return l.fielders_choice;
	default:
		return l.out;
	}
}

QString call_text(PitchCall call, const PanelLabels &l)
{
	switch (call) {
	case PitchCall::Ball:
		return l.ball;
	case PitchCall::CalledStrike:
		return l.called_strike;
	case PitchCall::SwingingStrike:
		return l.swinging_strike;
	case PitchCall::Foul:
		return l.foul;
	case PitchCall::InPlay:
		return l.in_play;
	case PitchCall::HitByPitch:
		return l.hit_by_pitch;
	default:
		return {};
	}
}

} // namespace

QString pitch_name(const std::string &type, bool spanish)
{
	const QString t = QString::fromStdString(type);
	if (!spanish)
		return t;
	static const std::pair<const char *, const char *> names[] = {
		{"Four-seam FB", "Recta de 4 costuras"}, {"Two-seam FB", "Recta de 2 costuras"}, {"Fastball", "Recta"},
		{"Sinker", "Sinker"},                     {"Cutter", "Cutter"},                    {"Changeup", "Cambio"},
		{"Slider", "Slider"},                     {"Sweeper", "Sweeper"},                  {"Curveball", "Curva"},
		{"Knuckle Curve", "Curva de nudillos"},   {"Slurve", "Slurve"},                    {"Splitter", "Splitter"},
		{"Forkball", "Tenedor"},                  {"Knuckleball", "Nudillos"},             {"Eephus", "Eephus"},
		{"Screwball", "Tirabuzón"},
	};
	for (const auto &[en, es] : names) {
		if (t.compare(QString::fromLatin1(en), Qt::CaseInsensitive) == 0)
			return QString::fromUtf8(es);
	}
	return t;
}

void fill_teams(PanelView &view, const Match &match, const ImageLookup &images)
{
	view.home.name = QString::fromStdString(match.home.short_name.empty() ? match.home.name : match.home.short_name);
	view.away.name = QString::fromStdString(match.away.short_name.empty() ? match.away.name : match.away.short_name);
	view.home.abbreviation = QString::fromStdString(match.home.abbreviation);
	view.away.abbreviation = QString::fromStdString(match.away.abbreviation);
	view.home.logo = images(match.home.logo_url);
	view.away.logo = images(match.away.logo_url);
	view.home.color = color_of(match.home, QColor(37, 99, 235));
	view.away.color = distinct_away(view.home.color, color_of(match.away, QColor(220, 38, 38)), match.away.alternate_color);
	if (match.started()) {
		view.home.score = QString::number(match.home.score.value_or(0));
		view.away.score = QString::number(match.away.score.value_or(0));
	}
}

void fill_diamond(PanelView &view, const Match &match, const GameDetails *details, const PanelLabels &labels,
		  bool replay)
{
	Diamond &d = view.diamond;
	d = Diamond{};
	view.outs_label = labels.outs;
	view.balls_label = labels.balls;
	view.strikes_label = labels.strikes;
	if (!match.in_progress() && !details)
		return;
	if (details) {
		const AtBat at_bat = current_at_bat(details->plays);
		if (!at_bat.batter.empty()) {
			d.known = true;
			d.batter = QString::fromStdString(at_bat.batter);
			d.pitcher = QString::fromStdString(at_bat.pitcher);
			d.balls = at_bat.balls;
			d.strikes = at_bat.strikes;
			d.outs = at_bat.outs;
			d.on_first = at_bat.on_first;
			d.on_second = at_bat.on_second;
			d.on_third = at_bat.on_third;
			d.inning = labels.inning ? labels.inning(at_bat.inning, at_bat.top) : QString::number(at_bat.inning);
			if (at_bat.result) {
				// Between batters: a clean count, the bases and outs the play left.
				d.balls = 0;
				d.strikes = 0;
			}
		}
	}
	if (replay)
		return; // the bases and the count as the replayed play left them
	// The scoreboard is the freshest while the game is on.
	if (match.in_progress() && match.situation) {
		const Situation &s = *match.situation;
		d.known = true;
		d.balls = s.balls;
		d.strikes = s.strikes;
		d.outs = s.outs;
		d.on_first = s.on_first;
		d.on_second = s.on_second;
		d.on_third = s.on_third;
		if (!s.batter.empty())
			d.batter = QString::fromStdString(s.batter);
		if (!s.pitcher.empty())
			d.pitcher = QString::fromStdString(s.pitcher);
	}
	if (!match.in_progress())
		d.known = false; // a finished game has no bases to show
}

void fill_field(PanelView &view, const GameDetails &details, const PanelLabels &labels)
{
	view.balls.clear();
	view.caption.clear();
	view.latest_team.clear();
	const auto balls = batted_balls(details.plays);
	for (const BattedBall &b : balls) {
		BallDot dot;
		dot.at = b.at;
		dot.home = b.play->batting == TeamSide::Home;
		dot.outcome = b.play->outcome;
		dot.trajectory = b.play->trajectory;
		dot.recency = b.recency;
		view.balls.push_back(dot);
	}
	if (!balls.empty()) {
		const Play &latest = *balls.front().play;
		// The batter: from the plate appearance's result.
		QString batter;
		for (const Play &play : details.plays) {
			if (play.kind == PlayKind::Result && play.at_bat == latest.at_bat) {
				batter = batter_of(play.text);
				break;
			}
		}
		view.caption = outcome_text(latest.outcome, labels) + QStringLiteral(" · ") +
			       (labels.inning ? labels.inning(latest.inning, latest.top) : QString::number(latest.inning));
		if (!batter.isEmpty())
			view.caption += QStringLiteral(" · ") + batter;
		view.latest_team = latest.batting == TeamSide::Home ? view.home.name : view.away.name;
	}
	view.no_balls = labels.no_balls;
	view.strip.clear();
	const auto &h = details.home_stats, &a = details.away_stats;
	if (!h.empty() && !a.empty()) {
		auto row = [&](const QString &label, const char *name) {
			view.strip.push_back(make_row(label, stat_text(h, name), stat_text(a, name), 0, 0));
		};
		row(labels.hits, "batting.hits");
		row(labels.home_runs, "batting.homeRuns");
		row(labels.strikeouts, "batting.strikeouts");
		row(labels.left_on_base, "batting.runnersLeftOnBase");
	}
}

void fill_strike_zone(PanelView &view, const GameDetails &details, const PanelLabels &labels)
{
	view.pitches.clear();
	view.at_bat_result.clear();
	const AtBat at_bat = current_at_bat(details.plays);
	for (const Play *pitch : at_bat.pitches) {
		if (!pitch->has_pitch)
			continue;
		PitchDot dot;
		dot.at = zone_point(*pitch);
		dot.call = pitch->call;
		dot.number = pitch->pitch_number;
		dot.type = pitch_name(pitch->pitch_type, labels.spanish);
		if (pitch->velocity > 0)
			dot.speed = QString::number(pitch->velocity) + QStringLiteral(" mph · ") +
				    QString::number(std::lround(pitch->velocity * 1.609344)) + QStringLiteral(" km/h");
		dot.call_text = call_text(pitch->call, labels);
		view.pitches.push_back(dot);
	}
	if (!at_bat.batter.empty())
		view.zone_title = labels.faces.arg(short_name(at_bat.pitcher), short_name(at_bat.batter));
	// The count as the plate appearance left it (the scoreboard's is fresher while live).
	if (!view.live || !view.diamond.known) {
		view.diamond.balls = at_bat.balls;
		view.diamond.strikes = at_bat.strikes;
		view.diamond.outs = at_bat.outs;
	}
	if (at_bat.result) {
		const std::optional<std::string> es = labels.spanish ? narrate_es(at_bat.result->text) : std::nullopt;
		view.at_bat_result = QString::fromStdString(es.value_or(at_bat.result->text));
	}
	view.no_pitches = labels.no_pitches;
	view.outs_label = labels.outs;
}

void fill_feed(PanelView &view, const GameDetails &details, size_t rows, const PanelLabels &labels)
{
	view.feed.clear();
	for (auto it = details.plays.rbegin(); it != details.plays.rend() && view.feed.size() < rows; ++it) {
		const Play &play = *it;
		// Results, innings and changes: every pitch would drown the rest.
		const bool shown = play.kind == PlayKind::Result || play.kind == PlayKind::InningStart ||
				   play.kind == PlayKind::Lineup;
		if (!shown || play.text.empty())
			continue;
		FeedLine line;
		line.clock = labels.inning ? labels.inning(play.inning, play.top) : QString::number(play.inning);
		const std::optional<std::string> spanish = labels.spanish ? narrate_es(play.text) : std::nullopt;
		line.text = QString::fromStdString(spanish.value_or(play.text)).simplified();
		line.kind = play.kind;
		line.outcome = play.outcome;
		line.side = play.kind == PlayKind::InningStart ? 0 : play.batting == TeamSide::Home ? 1 : -1;
		line.runs = play.runs;
		view.feed.push_back(line);
	}
	view.rows = rows;
}

void fill_stats(PanelView &view, const GameDetails &details, const PanelLabels &labels)
{
	view.stats.clear();
	const auto &h = details.home_stats, &a = details.away_stats;
	if (h.empty() || a.empty())
		return;
	auto add = [&](const QString &label, const char *name, bool fewer_is_better = false) {
		if (stat_text(h, name).isEmpty())
			return;
		const double hv = stat_number(h, name), av = stat_number(a, name);
		StatRow row = make_row(label, stat_text(h, name), stat_text(a, name), fewer_is_better ? av : hv,
				       fewer_is_better ? hv : av);
		view.stats.push_back(row);
	};
	add(labels.average, "batting.avg");
	add(labels.hits, "batting.hits");
	add(labels.rbis, "batting.RBIs");
	add(labels.home_runs, "batting.homeRuns");
	add(labels.walks, "batting.walks");
	add(labels.strikeouts, "batting.strikeouts", true);
	add(labels.left_on_base, "batting.runnersLeftOnBase", true);
	add(labels.errors_stat, "fielding.errors", true);
	view.stats.resize(std::min<size_t>(view.stats.size(), 8));
}

void fill_linescore(PanelView &view, const Match &match, const PanelLabels &labels)
{
	const size_t innings = std::max({match.home.linescores.size(), match.away.linescores.size(), size_t(9)});
	view.inning_names.clear();
	view.home_innings.clear();
	view.away_innings.clear();
	for (size_t i = 0; i < innings; ++i) {
		view.inning_names.push_back(QString::number(i + 1));
		if (i < match.away.linescores.size())
			view.away_innings.push_back(QString::number(match.away.linescores[i]));
		if (i < match.home.linescores.size())
			view.home_innings.push_back(QString::number(match.home.linescores[i]));
		else if (match.state == MatchState::Finished && i + 1 == innings && i < match.away.linescores.size())
			view.home_innings.push_back(QStringLiteral("X")); // the home team did not need to bat
	}
	view.runs_label = labels.runs_short;
	view.hits_label = labels.hits_short;
	view.errors_label = labels.errors_short;
	auto number = [](const std::optional<int> &v) { return v ? QString::number(*v) : QStringLiteral("-"); };
	view.home_hits = number(match.home.hits);
	view.away_hits = number(match.away.hits);
	view.home_errors = number(match.home.errors);
	view.away_errors = number(match.away.errors);
	view.home_record = QString::fromStdString(match.home.record);
	view.away_record = QString::fromStdString(match.away.record);
}

void fill_win_probability(PanelView &view, const GameDetails &details, const PanelLabels &labels)
{
	view.chance = details.win_probability;
	view.lead.clear();
	if (!view.chance.empty()) {
		view.chance_title = labels.chance_title;
		const double now = view.chance.back();
		view.home_chance = QString::number(std::lround(now * 100)) + QStringLiteral("%");
		view.away_chance = QString::number(100 - std::lround(now * 100)) + QStringLiteral("%");
	} else {
		view.chance_title = labels.lead_title;
		view.lead = lead_series(details.plays);
		view.home_chance = view.home.score;
		view.away_chance = view.away.score;
	}
}

void fill_table(PanelView &view, const StandingsGroup &group, const Match *match, size_t max_rows,
		const PanelLabels &labels, const ImageLookup &images)
{
	const std::string home_id = match ? match->home.id : std::string();
	const std::string away_id = match ? match->away.id : std::string();
	view.table.clear();
	view.table_title = QString::fromStdString(group.name);
	if (labels.spanish) {
		view.table_title.replace(QStringLiteral("American League"), QStringLiteral("Liga Americana"));
		view.table_title.replace(QStringLiteral("National League"), QStringLiteral("Liga Nacional"));
	}
	for (int i = 0; i < 5; ++i)
		view.table_header[i] = labels.table_header[i];
	for (const StandingRow &row : visible_rows(group, max_rows, home_id, away_id)) {
		TableRow out;
		out.rank = QString::number(row.rank);
		out.name = QString::fromStdString(row.short_name);
		out.logo = images(row.logo_url);
		out.wins = QString::number(row.wins);
		out.losses = QString::number(row.losses);
		out.pct = QString::fromStdString(row.win_pct);
		out.games_behind = QString::fromStdString(row.games_behind);
		out.streak = QString::fromStdString(row.streak);
		out.highlighted = !row.team_id.empty() && (row.team_id == home_id || row.team_id == away_id);
		view.table.push_back(out);
	}
}

void fill_round(PanelView &view, const Scoreboard &round, const Match *match, size_t rows, const QString &league_name,
		const std::function<QString(const Match &)> &status, const std::function<QString(const Match &)> &center,
		const PanelLabels &labels, const ImageLookup &images)
{
	std::vector<const Match *> order;
	for (const Match &m : round.matches)
		order.push_back(&m);
	auto rank = [](const Match &m) { return m.in_progress() ? 0 : m.state == MatchState::Scheduled ? 1 : 2; };
	std::stable_sort(order.begin(), order.end(), [&](const Match *a, const Match *b) {
		if (rank(*a) != rank(*b))
			return rank(*a) < rank(*b);
		return a->start_utc < b->start_utc;
	});
	view.round.clear();
	view.round_title = labels.round_title + QStringLiteral(" · ") + league_name;
	for (const Match *m : order) {
		if (view.round.size() >= rows)
			break;
		RoundRow row;
		row.home = QString::fromStdString(m->home.short_name.empty() ? m->home.name : m->home.short_name);
		row.away = QString::fromStdString(m->away.short_name.empty() ? m->away.name : m->away.short_name);
		row.home_logo = images(m->home.logo_url);
		row.away_logo = images(m->away.logo_url);
		row.center = center(*m);
		row.status = status(*m);
		row.live = m->in_progress();
		row.highlighted = match && m->id == match->id;
		view.round.push_back(row);
	}
	view.rows = rows;
}

} // namespace dscore::render
