#include "render/panel_painter.hpp"

#include <QFont>
#include <QFontMetricsF>
#include <QLinearGradient>
#include <QPainter>
#include <QPainterPath>
#include <QRadialGradient>
#include <QTransform>

#include <algorithm>
#include <cmath>

namespace dscore::render {
namespace {

constexpr qreal kW = 1000;
const QColor kInk(12, 14, 20);
const QColor kPanel(18, 20, 28, 235);
const QColor kLiveRed(225, 29, 46);
const QColor kReplayAmber(245, 165, 36);
const QColor kReplayInk(27, 29, 36);

QFont font(qreal px, int weight, qreal spacing = 0)
{
	QFont f;
	f.setFamilies({QStringLiteral("Inter Display"), QStringLiteral("Inter"), QStringLiteral("Segoe UI"),
		       QStringLiteral("Helvetica Neue"), QStringLiteral("Arial")});
	f.setPixelSize(std::max(1, static_cast<int>(px)));
	f.setWeight(QFont::Weight(weight));
	f.setStyleStrategy(QFont::PreferAntialias);
	if (spacing != 0)
		f.setLetterSpacing(QFont::AbsoluteSpacing, spacing);
	return f;
}

QFont fit(const QString &text, qreal width, qreal max_px, int weight, qreal spacing = 0)
{
	QFont f = font(max_px, weight, spacing);
	const qreal advance = QFontMetricsF(f).horizontalAdvance(text);
	if (width > 0 && advance > width)
		f = font(std::max(max_px * 0.5, max_px * width / advance * 0.97), weight);
	return f;
}

QColor alpha(QColor c, int a)
{
	c.setAlpha(std::clamp(a, 0, 255));
	return c;
}

// Readable as a fill under white text, and distinct from the grass.
QColor team_tone(QColor c)
{
	for (int i = 0; i < 8 && c.lightnessF() > 0.55; ++i)
		c = c.darker(115);
	return c;
}

void text(QPainter &p, const QRectF &r, const QString &s, int align, const QColor &c, bool shadow = true)
{
	if (r.width() <= 0)
		return;
	const QString shown = QFontMetricsF(p.font()).elidedText(s, Qt::ElideRight, r.width());
	if (shadow) {
		p.setPen(QColor(0, 0, 0, 120 * c.alpha() / 255));
		p.drawText(r.translated(0, 1.5), align, shown);
	}
	p.setPen(c);
	p.drawText(r, align, shown);
}

void contained(QPainter &p, const QImage &image, const QRectF &r, qreal opacity = 1)
{
	if (image.isNull() || r.isEmpty())
		return;
	const QSizeF s = QSizeF(image.size()).scaled(r.size(), Qt::KeepAspectRatio);
	p.save();
	p.setOpacity(p.opacity() * opacity);
	p.drawImage(QRectF(r.center().x() - s.width() / 2, r.center().y() - s.height() / 2, s.width(), s.height()), image);
	p.restore();
}

QPainterPath rounded(const QRectF &r, qreal radius)
{
	QPainterPath path;
	path.addRoundedRect(r, radius, radius);
	return path;
}

void live_pill(QPainter &p, QPointF center, qreal h, const PanelView &v)
{
	p.setFont(font(h * 0.55, QFont::Bold, 0.5));
	const qreal tw = QFontMetricsF(p.font()).horizontalAdvance(v.status);
	const bool dotted = v.live && !v.replay;
	const qreal dot = dotted ? h * 0.3 : 0;
	const qreal gap = dotted ? dot * 0.8 : 0;
	const qreal w = tw + dot + gap + h * 0.9;
	const QRectF pill(center.x() - w / 2, center.y() - h / 2, w, h);
	p.fillPath(rounded(pill, h / 2), v.replay ? kReplayAmber : v.live ? kLiveRed : QColor(48, 52, 66));
	const qreal x = pill.center().x() - (tw + dot + gap) / 2;
	if (dotted) {
		p.save();
		p.setPen(Qt::NoPen);
		p.setBrush(QColor(255, 255, 255, static_cast<int>(255 * v.blink)));
		p.drawEllipse(QRectF(x, pill.center().y() - dot / 2, dot, dot));
		p.restore();
	}
	text(p, QRectF(x + dot + gap, pill.top(), tw + 2, h), v.status, Qt::AlignVCenter | Qt::AlignLeft,
	     v.replay ? kReplayInk : Qt::white, false);
}

// The width of the pill `live_pill` draws at height `h`.
qreal pill_width(QPainter &p, qreal h, const PanelView &v)
{
	p.setFont(font(h * 0.55, QFont::Bold, 0.5));
	return QFontMetricsF(p.font()).horizontalAdvance(v.status) + h * 0.9;
}

// Crests, names and score across the top of a panel.
void header(QPainter &p, const QRectF &r, const PanelView &v)
{
	p.fillPath(rounded(r, 14), kPanel);
	const qreal crest = r.height() * 0.72;
	const qreal pad = r.height() * 0.18;
	contained(p, v.home.logo, QRectF(r.left() + pad, r.center().y() - crest / 2, crest, crest));
	contained(p, v.away.logo, QRectF(r.right() - pad - crest, r.center().y() - crest / 2, crest, crest));
	// Team color ticks along the bottom edge.
	p.save();
	p.setClipPath(rounded(r, 14));
	p.fillRect(QRectF(r.left(), r.bottom() - 4, r.width() / 2, 4), v.home.color);
	p.fillRect(QRectF(r.center().x(), r.bottom() - 4, r.width() / 2, 4), v.away.color);
	p.restore();

	const qreal score_w = 170;
	const QRectF score(r.center().x() - score_w / 2, r.top() + 4, score_w, r.height() * 0.6);
	const bool scored = !v.home.score.isEmpty();
	p.setFont(font(r.height() * 0.44, QFont::Black));
	text(p, score, scored ? v.home.score + QStringLiteral(" - ") + v.away.score : QStringLiteral("vs"), Qt::AlignCenter,
	     Qt::white);
	live_pill(p, QPointF(r.center().x(), r.bottom() - r.height() * 0.22), r.height() * 0.26, v);

	const qreal name_left = r.left() + pad + crest + 14;
	const QRectF home_name(name_left, r.top(), score.left() - 10 - name_left, r.height());
	const QRectF away_name(score.right() + 10, r.top(), r.right() - pad - crest - 14 - score.right() - 10, r.height());
	p.setFont(fit(v.home.name.toUpper(), home_name.width(), r.height() * 0.3, QFont::Black, 0.5));
	text(p, home_name, v.home.name.toUpper(), Qt::AlignVCenter | Qt::AlignLeft, Qt::white);
	p.setFont(fit(v.away.name.toUpper(), away_name.width(), r.height() * 0.3, QFont::Black, 0.5));
	text(p, away_name, v.away.name.toUpper(), Qt::AlignVCenter | Qt::AlignRight, Qt::white);
}

void stat_strip(QPainter &p, const QRectF &r, const std::vector<StatRow> &rows)
{
	if (rows.empty())
		return;
	p.fillPath(rounded(r, 12), kPanel);
	const qreal cell = r.width() / rows.size();
	for (size_t i = 0; i < rows.size(); ++i) {
		const QRectF c(r.left() + cell * i, r.top(), cell, r.height());
		if (i > 0) {
			p.fillRect(QRectF(c.left(), c.top() + 10, 1, c.height() - 20), QColor(255, 255, 255, 40));
		}
		p.setFont(font(r.height() * 0.24, QFont::DemiBold, 1.5));
		text(p, QRectF(c.left(), c.top() + 4, c.width(), c.height() * 0.4), rows[i].label.toUpper(), Qt::AlignCenter,
		     QColor(255, 255, 255, 170), false);
		p.setFont(font(r.height() * 0.36, QFont::Black));
		text(p, QRectF(c.left(), c.top() + c.height() * 0.4, c.width(), c.height() * 0.55),
		     rows[i].home + QStringLiteral("  –  ") + rows[i].away, Qt::AlignCenter, Qt::white);
	}
}

// The stands, the advertising boards and the floodlit sky around a perspective court.
void draw_stadium(QPainter &p, const QRectF &area, const QPolygonF &field_quad, const QString &board_text)
{
	QLinearGradient sky(area.topLeft(), area.bottomLeft());
	sky.setColorAt(0, QColor(10, 12, 20));
	sky.setColorAt(1, QColor(26, 30, 42));
	p.fillPath(rounded(area, 16), sky);
	p.save();
	p.setClipPath(rounded(area, 16));
	// Rows of seats: thin bands above the far sideline.
	const qreal far_y = field_quad[0].y();
	for (int i = 0; i < 14; ++i) {
		const qreal y = area.top() + (far_y - 30 - area.top()) * i / 14.0;
		p.fillRect(QRectF(area.left(), y, area.width(), 3), QColor(255, 255, 255, 10 + i));
	}
	// Floodlight glow.
	for (const qreal x : {area.left() + area.width() * 0.12, area.right() - area.width() * 0.12}) {
		QRadialGradient glow(QPointF(x, area.top() + 10), area.width() * 0.25);
		glow.setColorAt(0, QColor(255, 255, 230, 60));
		glow.setColorAt(1, QColor(255, 255, 230, 0));
		p.fillRect(area, glow);
	}
	// The crowd: small dots in muted colors over the stands, placed the same way on
	// every frame so they do not flicker.
	uint32_t seed = 20261122;
	auto next = [&seed] {
		seed = seed * 1664525u + 1013904223u;
		return (seed >> 8) / 16777216.0;
	};
	const QColor crowd[] = {QColor(200, 205, 215), QColor(150, 155, 170), QColor(210, 60, 60), QColor(60, 110, 200),
				QColor(230, 200, 90), QColor(90, 95, 110)};
	p.setPen(Qt::NoPen);
	const qreal stand_bottom = far_y - 30;
	for (int i = 0; i < 1600; ++i) {
		const qreal t = next();
		const qreal y = area.top() + 8 + t * (stand_bottom - area.top() - 8);
		const qreal x = area.left() + next() * area.width();
		const qreal r = 1.2 + 1.6 * t;
		QColor c = crowd[static_cast<int>(next() * 6) % 6];
		c.setAlpha(static_cast<int>(70 + 90 * t));
		p.setBrush(c);
		p.drawEllipse(QPointF(x, y), r, r);
	}
	// Side stands, darker, running down towards the near corners.
	for (const bool left : {true, false}) {
		QPolygonF side;
		const QPointF far_corner = left ? field_quad[0] : field_quad[1];
		const QPointF near_corner = left ? field_quad[3] : field_quad[2];
		const qreal edge = left ? area.left() : area.right();
		side << QPointF(edge, far_y - 30) << QPointF(far_corner.x() + (left ? -34 : 34), far_y - 8)
		     << QPointF(near_corner.x() + (left ? -12 : 12), near_corner.y()) << QPointF(edge, near_corner.y());
		QLinearGradient shade(QPointF(edge, 0), QPointF(far_corner.x(), 0));
		shade.setColorAt(0, QColor(8, 10, 16, 235));
		shade.setColorAt(1, QColor(18, 22, 32, 200));
		p.setBrush(shade);
		p.drawPolygon(side);
	}
	// Advertising boards along the far sideline.
	const QRectF boards(field_quad[0].x() - 30, far_y - 26, field_quad[1].x() - field_quad[0].x() + 60, 18);
	p.fillRect(boards, QColor(16, 18, 26));
	p.setFont(font(11, QFont::Black, 2));
	const qreal step = QFontMetricsF(p.font()).horizontalAdvance(board_text) + 40;
	for (qreal x = boards.left() + 10; x < boards.right(); x += step)
		text(p, QRectF(x, boards.top(), step, boards.height()), board_text, Qt::AlignVCenter | Qt::AlignLeft,
		     QColor(255, 255, 255, 150), false);
	p.fillRect(QRectF(boards.left(), boards.bottom(), boards.width(), 2), QColor(255, 255, 255, 40));
	p.restore();
}

// --- the field --------------------------------------------------------------

const QColor kGrass(46, 125, 62);
const QColor kDirt(176, 122, 72);
const QColor kChalk(255, 255, 255, 235);

// The fence: 330 ft down the lines, 400 ft to center.
qreal fence_at(qreal angle)
{
	return 330 + 70 * std::cos(2 * angle);
}

// A fair-territory fan from home plate out to `scale` times the fence.
QPainterPath fan(qreal scale, qreal minus = 0)
{
	QPainterPath path;
	path.moveTo(0, 0);
	for (int i = 0; i <= 90; ++i) {
		const qreal angle = (-45 + i) * M_PI / 180;
		const qreal r = fence_at(angle) * scale - minus;
		path.lineTo(r * std::sin(angle), -r * std::cos(angle));
	}
	path.closeSubpath();
	return path;
}

// Where the field sits on screen: a flat drawing in feet (home plate at the origin,
// center field up) mapped onto the frame, tilted in perspective.
struct Field {
	QTransform t; // flat feet -> screen
	bool perspective = false;
	QPointF map(const FieldPoint &pt) const { return t.map(QPointF(pt.x, -pt.y)); }
	// Markers shrink with distance in perspective.
	qreal scale(const FieldPoint &pt) const { return perspective ? 1.05 - 0.45 * std::clamp(pt.y / 420.0, 0.0, 1.0) : 1.0; }
};

// The flat drawing: grass, dirt, lines and bases, in feet.
void draw_diamond(QPainter &p, const QColor &home_tone)
{
	p.setPen(Qt::NoPen);
	// Stands beyond the fence are drawn by the caller; here the playing field.
	p.setBrush(kGrass);
	p.drawPath(fan(1.0));
	// Mowing: bands across the outfield.
	p.save();
	p.setClipPath(fan(1.0));
	for (int i = 0; i < 14; ++i) {
		const qreal r0 = 130 + i * 22;
		QPainterPath ring;
		ring.addEllipse(QPointF(0, 0), r0 + 11, r0 + 11);
		QPainterPath inner;
		inner.addEllipse(QPointF(0, 0), r0, r0);
		p.fillPath(ring.subtracted(inner), QColor(255, 255, 255, i % 2 ? 10 : 0));
	}
	p.restore();
	// Warning track.
	QPainterPath track = fan(1.0).subtracted(fan(1.0, 15));
	p.fillPath(track, kDirt.darker(108));
	// Infield dirt: the arc 95 ft around the rubber, and the home plate circle.
	QPainterPath dirt;
	dirt.addEllipse(QPointF(0, -60.5), 95, 95);
	dirt = dirt.intersected(fan(1.0));
	QPainterPath plate_area;
	plate_area.addEllipse(QPointF(0, 0), 13, 13);
	p.fillPath(dirt.united(plate_area), kDirt);
	// Infield grass: the diamond inside the base paths.
	const qreal b = 90 / std::sqrt(2.0);
	QPolygonF grass;
	grass << QPointF(0, -8) << QPointF(b - 6, -b) << QPointF(0, -2 * b + 8) << QPointF(-b + 6, -b);
	p.setBrush(kGrass.lighter(104));
	p.drawPolygon(grass);
	// Mound, and dirt cut-outs around the bases.
	p.setBrush(kDirt);
	p.drawEllipse(QPointF(0, -60.5), 9, 9);
	for (const QPointF base : {QPointF(b, -b), QPointF(0, -2 * b), QPointF(-b, -b)})
		p.drawEllipse(base, 8, 8);
	// Foul lines out to the fence, and the base paths.
	p.setPen(QPen(kChalk, 1.6));
	const qreal line = fence_at(M_PI / 4);
	p.drawLine(QPointF(0, 0), QPointF(line * std::sin(M_PI / 4), -line * std::cos(M_PI / 4)));
	p.drawLine(QPointF(0, 0), QPointF(-line * std::sin(M_PI / 4), -line * std::cos(M_PI / 4)));
	p.setPen(QPen(QColor(255, 255, 255, 90), 1));
	p.drawLine(QPointF(b, -b), QPointF(0, -2 * b));
	p.drawLine(QPointF(0, -2 * b), QPointF(-b, -b));
	// Batter's boxes in the home team's color, then the bases and home plate.
	p.setPen(QPen(kChalk, 1.2));
	p.setBrush(alpha(home_tone, 70));
	p.drawRect(QRectF(-7.5, -3, 4, 6));
	p.drawRect(QRectF(3.5, -3, 4, 6));
	p.setPen(Qt::NoPen);
	p.setBrush(Qt::white);
	for (const QPointF base : {QPointF(b, -b), QPointF(0, -2 * b), QPointF(-b, -b)}) {
		QPolygonF square;
		square << base + QPointF(0, -3) << base + QPointF(3, 0) << base + QPointF(0, 3) << base + QPointF(-3, 0);
		p.drawPolygon(square);
	}
	QPolygonF plate;
	plate << QPointF(-1.4, -1.4) << QPointF(1.4, -1.4) << QPointF(1.4, 0) << QPointF(0, 1.4) << QPointF(-1.4, 0);
	p.drawPolygon(plate);
	// The rubber.
	p.drawRect(QRectF(-1.5, -61, 3, 1));
	// Fence.
	p.setPen(QPen(QColor(20, 40, 28), 3));
	p.setBrush(Qt::NoBrush);
	QPainterPath wall;
	for (int i = 0; i <= 90; ++i) {
		const qreal angle = (-45 + i) * M_PI / 180;
		const QPointF at(fence_at(angle) * std::sin(angle), -fence_at(angle) * std::cos(angle));
		if (i == 0)
			wall.moveTo(at);
		else
			wall.lineTo(at);
	}
	p.drawPath(wall);
}

// The flat area drawn: from the foul poles out past the fence, home plate near the bottom.
const QRectF kFlat(-360, -440, 720, 500);

Field draw_field(QPainter &p, const QRectF &area, const PanelView &v)
{
	Field field;
	const QColor home_tone = team_tone(v.home.color);
	if (v.field_view == FieldView::TopDown) {
		p.save();
		p.setClipPath(rounded(area, 16));
		QLinearGradient seats(area.topLeft(), area.bottomLeft());
		seats.setColorAt(0, QColor(14, 16, 24));
		seats.setColorAt(1, QColor(26, 30, 40));
		p.fillRect(area, seats);
		// The crowd beyond the fence.
		uint32_t seed = 20261028;
		auto next = [&seed] {
			seed = seed * 1664525u + 1013904223u;
			return (seed >> 8) / 16777216.0;
		};
		p.setPen(Qt::NoPen);
		for (int i = 0; i < 900; ++i) {
			QColor c = QColor::fromHsv(static_cast<int>(next() * 360), 60 + static_cast<int>(next() * 120), 200);
			c.setAlpha(60 + static_cast<int>(next() * 80));
			p.setBrush(c);
			p.drawEllipse(QPointF(area.left() + next() * area.width(), area.top() + next() * area.height()), 1.6, 1.6);
		}
		const qreal s = std::min(area.width() / kFlat.width(), area.height() / kFlat.height());
		field.t.translate(area.center().x() - kFlat.center().x() * s, area.center().y() - kFlat.center().y() * s);
		field.t.scale(s, s);
		p.setTransform(field.t, true);
		draw_diamond(p, home_tone);
		p.restore();
		return field;
	}
	// Perspective: from the stands behind home plate, the outfield far away.
	field.perspective = true;
	const QPolygonF quad = {QPointF(area.left() + area.width() * 0.02, area.top() + area.height() * 0.2),
				QPointF(area.right() - area.width() * 0.02, area.top() + area.height() * 0.2),
				QPointF(area.right() + area.width() * 0.35, area.bottom() + area.height() * 0.02),
				QPointF(area.left() - area.width() * 0.35, area.bottom() + area.height() * 0.02)};
	QPolygonF flat;
	flat << kFlat.topLeft() << kFlat.topRight() << kFlat.bottomRight() << kFlat.bottomLeft();
	QTransform::quadToQuad(flat, quad, field.t);
	draw_stadium(p, area, QPolygonF({quad[0] + QPointF(area.width() * 0.1, 0), quad[1] - QPointF(area.width() * 0.1, 0),
					 quad[2], quad[3]}),
		     v.board_text);
	p.save();
	p.setClipPath(rounded(area, 16));
	p.setTransform(field.t, true);
	// Foul territory, then the field.
	p.fillRect(kFlat.adjusted(-200, 0, 200, 80), QColor(40, 104, 54));
	draw_diamond(p, home_tone);
	p.restore();
	return field;
}

QColor outcome_color(Outcome outcome, const QColor &team)
{
	switch (outcome) {
	case Outcome::HomeRun:
		return QColor(250, 204, 21);
	case Outcome::Error:
		return QColor(249, 115, 22);
	default:
		return team.lighter(118);
	}
}

void draw_ball_dot(QPainter &p, const Field &field, const BallDot &d, const QColor &team)
{
	const QPointF at = field.map(d.at);
	const qreal s = field.scale(d.at);
	p.save();
	p.setOpacity(d.recency < 10 ? 1.0 : 0.75);
	if (is_hit(d.outcome) || d.outcome == Outcome::Error) {
		p.setPen(QPen(Qt::white, 1.8));
		p.setBrush(outcome_color(d.outcome, team));
		const qreal r = (d.outcome == Outcome::HomeRun ? 11 : 8.5) * s;
		p.drawEllipse(at, r, r * (field.perspective ? 0.8 : 1.0));
	} else {
		p.setPen(QPen(team.lighter(150), 2.6 * s));
		p.setBrush(alpha(kInk, 120));
		const qreal r = 6.5 * s;
		p.drawEllipse(at, r, r * (field.perspective ? 0.8 : 1.0));
	}
	p.restore();
}

// The latest ball in play: its path from the plate, a pulsing ring and its tag.
void draw_latest_ball(QPainter &p, const Field &field, const BallDot &d, const PanelView &v, const QColor &team,
		      const QRectF &area)
{
	const QPointF from = field.map({0, 0});
	const QPointF at = field.map(d.at);
	const qreal s = field.scale(d.at);
	const bool flying = v.ball_progress < 1.0;
	const double t = flying ? v.ball_progress * v.ball_progress * (3 - 2 * v.ball_progress) : 1.0;
	// How high it goes: fly balls and pop-ups climb, line drives barely, grounders stay down.
	const qreal height = d.trajectory == 'F' || d.trajectory == 'P' ? 150 : d.trajectory == 'L' ? 40 : 0;
	auto lifted = [&](double u) {
		const QPointF ground = from + (at - from) * u;
		return ground - QPointF(0, std::sin(M_PI * u) * height * (field.perspective ? 0.8 : 0.6));
	};
	QPainterPath path;
	path.moveTo(from);
	for (int i = 1; i <= 24; ++i)
		path.lineTo(lifted(t * i / 24.0));
	p.save();
	p.setPen(QPen(QColor(255, 255, 255, 200), 2.4, Qt::DashLine, Qt::RoundCap));
	p.setBrush(Qt::NoBrush);
	p.drawPath(path);
	p.restore();
	if (flying) {
		const QPointF ball = lifted(t);
		p.save();
		p.setPen(Qt::NoPen);
		p.setBrush(QColor(0, 0, 0, 80));
		p.drawEllipse(from + (at - from) * t, 6 * s, 3 * s);
		p.setPen(QPen(QColor(200, 40, 40), 1.2));
		p.setBrush(Qt::white);
		p.drawEllipse(ball, 7 * s, 7 * s);
		p.restore();
		return;
	}
	p.save();
	const qreal grow = (16 + 28 * v.pulse) * s;
	p.setPen(QPen(alpha(Qt::white, static_cast<int>(230 * (1 - v.pulse))), 3));
	p.setBrush(Qt::NoBrush);
	p.drawEllipse(at, grow, grow * (field.perspective ? 0.7 : 1.0));
	p.restore();
	if (v.caption.isEmpty())
		return;
	const QString top = v.latest_team.toUpper();
	const QFont top_font = font(19, QFont::Black, 0.5), bottom_font = font(16, QFont::Bold);
	const qreal w = std::min<qreal>(std::max(QFontMetricsF(top_font).horizontalAdvance(top),
						 QFontMetricsF(bottom_font).horizontalAdvance(v.caption)) + 30,
					400);
	const qreal h_top = 32, h_bottom = 28;
	const QRectF candidates[] = {QRectF(at.x() + 22, at.y() - h_top - h_bottom / 2, w, h_top + h_bottom),
				     QRectF(at.x() - w - 22, at.y() - h_top - h_bottom / 2, w, h_top + h_bottom),
				     QRectF(at.x() - w / 2, at.y() + 30, w, h_top + h_bottom),
				     QRectF(at.x() - w / 2, at.y() - 34 - h_top - h_bottom, w, h_top + h_bottom)};
	const QRectF bounds = area.adjusted(10, 10, -10, -10);
	QRectF tag = candidates[at.x() > area.center().x() ? 1 : 0];
	for (const QRectF &candidate : candidates) {
		if (bounds.contains(candidate)) {
			tag = candidate;
			break;
		}
	}
	tag.moveLeft(std::clamp(tag.left(), bounds.left(), bounds.right() - tag.width()));
	tag.moveTop(std::clamp(tag.top(), bounds.top(), bounds.bottom() - tag.height()));
	const QRectF top_rect(tag.left(), tag.top(), tag.width(), h_top);
	const QRectF bottom_rect(tag.left(), tag.top() + h_top, tag.width(), h_bottom);
	p.save();
	p.setPen(Qt::NoPen);
	p.setBrush(QColor(0, 0, 0, 90));
	p.drawRoundedRect(tag.translated(0, 4), 8, 8);
	p.setBrush(team);
	p.drawRoundedRect(top_rect, 8, 8);
	p.drawRect(top_rect.adjusted(0, h_top / 2, 0, 0));
	p.setBrush(QColor(14, 16, 22, 240));
	p.drawRoundedRect(bottom_rect, 8, 8);
	p.drawRect(bottom_rect.adjusted(0, 0, 0, -h_bottom / 2));
	p.restore();
	p.setFont(top_font);
	text(p, top_rect.adjusted(14, 0, -14, 0), top, Qt::AlignVCenter | Qt::AlignLeft, Qt::white);
	p.setFont(bottom_font);
	text(p, bottom_rect.adjusted(14, 0, -14, 0), v.caption, Qt::AlignVCenter | Qt::AlignLeft, QColor(255, 255, 255, 230),
	     false);
}

// Bases, outs and count in a corner, like a TV bug.
void draw_situation(QPainter &p, const QRectF &r, const PanelView &v)
{
	const Diamond &d = v.diamond;
	p.fillPath(rounded(r, 12), QColor(10, 12, 18, 225));
	// Bases: three diamonds, filled when a runner is on.
	const QPointF c(r.left() + 58, r.top() + 46);
	const qreal size = 15;
	auto base = [&](QPointF at, bool on) {
		QPolygonF square;
		square << at + QPointF(0, -size) << at + QPointF(size, 0) << at + QPointF(0, size) << at + QPointF(-size, 0);
		p.setPen(QPen(QColor(255, 255, 255, 200), 2));
		p.setBrush(on ? QColor(250, 204, 21) : QColor(255, 255, 255, 25));
		p.drawPolygon(square);
	};
	base(c + QPointF(0, -18), d.on_second);
	base(c + QPointF(24, 6), d.on_first);
	base(c + QPointF(-24, 6), d.on_third);
	// Outs.
	for (int i = 0; i < 3; ++i) {
		p.setPen(QPen(QColor(255, 255, 255, 180), 1.6));
		p.setBrush(i < d.outs ? QColor(239, 68, 68) : QColor(255, 255, 255, 20));
		p.drawEllipse(QPointF(r.left() + 30 + i * 22, r.bottom() - 18), 7, 7);
	}
	p.setFont(font(12, QFont::Bold, 1));
	text(p, QRectF(r.left() + 96, r.bottom() - 30, 50, 24), v.outs_label, Qt::AlignVCenter | Qt::AlignLeft,
	     QColor(255, 255, 255, 170), false);
	// Count and inning.
	const QRectF right(r.left() + 120, r.top() + 8, r.width() - 130, r.height() - 16);
	p.setFont(font(26, QFont::Black));
	text(p, QRectF(right.left(), right.top(), right.width(), 34), QString::number(d.balls) + QStringLiteral(" - ") +
								       QString::number(d.strikes),
	     Qt::AlignCenter, Qt::white);
	p.setFont(font(11, QFont::Bold, 1.5));
	text(p, QRectF(right.left(), right.top() + 32, right.width(), 16), v.balls_label + QStringLiteral("  ·  ") + v.strikes_label,
	     Qt::AlignCenter, QColor(255, 255, 255, 150), false);
	p.setFont(font(15, QFont::Black, 1));
	text(p, QRectF(right.left(), right.top() + 52, right.width(), 24), d.inning, Qt::AlignCenter, QColor(250, 204, 21),
	     false);
	// Who faces whom, under the box.
	if (!d.batter.isEmpty()) {
		p.setFont(fit(d.batter, right.width(), 13, QFont::DemiBold));
		text(p, QRectF(right.left(), right.top() + 76, right.width(), 18), d.batter, Qt::AlignCenter, Qt::white, false);
	}
}

void paint_field(QPainter &p, const PanelView &v)
{
	const QRectF area(0, 0, kW, 600);
	const Field field = draw_field(p, area, v);
	std::vector<const BallDot *> order;
	for (const BallDot &d : v.balls)
		order.push_back(&d);
	std::stable_sort(order.begin(), order.end(), [](auto *a, auto *b) { return a->recency > b->recency; });
	const BallDot *latest = nullptr;
	for (const BallDot *d : order) {
		if (d->recency == 0) {
			latest = d;
			continue;
		}
		draw_ball_dot(p, field, *d, team_tone(d->home ? v.home.color : v.away.color));
	}
	if (latest) {
		const QColor team = team_tone(latest->home ? v.home.color : v.away.color);
		if (v.ball_progress >= 1.0)
			draw_ball_dot(p, field, *latest, team);
		draw_latest_ball(p, field, *latest, v, team, area);
	} else if (!v.no_balls.isEmpty()) {
		const QRectF r(area.center().x() - 260, area.top() + 60, 520, 56);
		p.fillPath(rounded(r, 28), QColor(0, 0, 0, 150));
		p.setFont(font(20, QFont::DemiBold));
		text(p, r, v.no_balls, Qt::AlignCenter, Qt::white);
	}
	if (v.diamond.known)
		draw_situation(p, QRectF(area.right() - 262, area.bottom() - 124, 248, 110), v);
	stat_strip(p, QRectF(0, 612, kW, 70), v.strip);
	if (v.replay)
		live_pill(p, QPointF(kW / 2.0, 30), 34, v);
}

// --- the strike zone ---------------------------------------------------------

QColor call_color(PitchCall call)
{
	switch (call) {
	case PitchCall::Ball:
		return QColor(34, 197, 94);
	case PitchCall::CalledStrike:
	case PitchCall::SwingingStrike:
		return QColor(239, 68, 68);
	case PitchCall::Foul:
		return QColor(249, 115, 22);
	case PitchCall::InPlay:
		return QColor(59, 130, 246);
	case PitchCall::HitByPitch:
		return QColor(168, 85, 247);
	default:
		return QColor(148, 163, 184);
	}
}

void paint_strike_zone(QPainter &p, const PanelView &v)
{
	const QRectF body(0, 0, kW, 560);
	p.fillPath(rounded(body, 16), kPanel);
	// Title: who faces whom, and the count.
	p.setFont(fit(v.zone_title, 620, 24, QFont::Black, 0.5));
	text(p, QRectF(24, 10, 640, 44), v.zone_title, Qt::AlignLeft | Qt::AlignVCenter, Qt::white);
	const Diamond &d = v.diamond;
	p.setFont(font(26, QFont::Black));
	text(p, QRectF(body.right() - 300, 10, 180, 44),
	     QString::number(d.balls) + QStringLiteral("-") + QString::number(d.strikes), Qt::AlignRight | Qt::AlignVCenter,
	     Qt::white);
	for (int i = 0; i < 3; ++i) {
		p.setPen(QPen(QColor(255, 255, 255, 180), 1.6));
		p.setBrush(i < d.outs ? QColor(239, 68, 68) : QColor(255, 255, 255, 20));
		p.drawEllipse(QPointF(body.right() - 96 + i * 22, 32), 7, 7);
	}
	p.setFont(font(12, QFont::Bold, 1));
	text(p, QRectF(body.right() - 110, 42, 90, 20), v.outs_label, Qt::AlignCenter, QColor(255, 255, 255, 150), false);

	// The zone, as the catcher sees it.
	const QRectF canvas(24, 70, 440, 470);
	p.fillPath(rounded(canvas, 14), QColor(255, 255, 255, 8));
	const QRectF zone(canvas.center().x() - 80, canvas.top() + 110, 160, 190);
	p.setPen(QPen(QColor(255, 255, 255, 40), 1));
	for (int i = 1; i < 3; ++i) {
		p.drawLine(QPointF(zone.left() + zone.width() * i / 3, zone.top()), QPointF(zone.left() + zone.width() * i / 3, zone.bottom()));
		p.drawLine(QPointF(zone.left(), zone.top() + zone.height() * i / 3), QPointF(zone.right(), zone.top() + zone.height() * i / 3));
	}
	p.setPen(QPen(QColor(255, 255, 255, 220), 2.4));
	p.setBrush(Qt::NoBrush);
	p.drawRect(zone);
	// Home plate under it.
	QPolygonF plate;
	const qreal py = zone.bottom() + 100;
	plate << QPointF(zone.left(), py) << QPointF(zone.right(), py) << QPointF(zone.right(), py + 14)
	      << QPointF(zone.center().x(), py + 30) << QPointF(zone.left(), py + 14);
	p.setPen(QPen(QColor(255, 255, 255, 120), 1.6));
	p.setBrush(QColor(255, 255, 255, 30));
	p.drawPolygon(plate);
	if (v.pitches.empty()) {
		p.setFont(font(18, QFont::DemiBold));
		text(p, QRectF(canvas.left(), zone.center().y() - 20, canvas.width(), 40), v.no_pitches, Qt::AlignCenter,
		     QColor(255, 255, 255, 180), false);
	}
	auto place = [&](const ZonePoint &z) {
		return QPointF(std::clamp(zone.center().x() + z.x * zone.width() / 2, canvas.left() + 18, canvas.right() - 18),
			       std::clamp(zone.center().y() + z.y * zone.height() / 2, canvas.top() + 18, canvas.bottom() - 18));
	};
	for (size_t i = 0; i < v.pitches.size(); ++i) {
		const PitchDot &pitch = v.pitches[i];
		const QPointF at = place(pitch.at);
		const bool latest = i + 1 == v.pitches.size();
		if (latest) {
			const qreal grow = 18 + 18 * v.pulse;
			p.setPen(QPen(alpha(Qt::white, static_cast<int>(220 * (1 - v.pulse))), 2.4));
			p.setBrush(Qt::NoBrush);
			p.drawEllipse(at, grow, grow);
		}
		p.setPen(QPen(Qt::white, 2));
		p.setBrush(call_color(pitch.call));
		p.drawEllipse(at, 16, 16);
		p.setFont(font(15, QFont::Black));
		text(p, QRectF(at.x() - 16, at.y() - 16, 32, 32), QString::number(pitch.number), Qt::AlignCenter, Qt::white,
		     false);
	}

	// The list: number, type, speed and call, the latest at the bottom.
	const QRectF list(484, 70, body.width() - 508, 470);
	const size_t shown = std::min<size_t>(v.pitches.size(), 9);
	const qreal row_h = 46;
	for (size_t k = 0; k < shown; ++k) {
		const PitchDot &pitch = v.pitches[v.pitches.size() - shown + k];
		const QRectF row(list.left(), list.top() + row_h * k, list.width(), row_h - 6);
		p.fillPath(rounded(row, 8), QColor(255, 255, 255, k + 1 == shown ? 26 : 10));
		p.setPen(Qt::NoPen);
		p.setBrush(call_color(pitch.call));
		p.drawEllipse(QPointF(row.left() + 22, row.center().y()), 13, 13);
		p.setFont(font(14, QFont::Black));
		text(p, QRectF(row.left() + 9, row.top(), 26, row.height()), QString::number(pitch.number), Qt::AlignCenter,
		     Qt::white, false);
		p.setFont(fit(pitch.type, 190, 16, QFont::Bold));
		text(p, QRectF(row.left() + 44, row.top(), 190, row.height()), pitch.type, Qt::AlignVCenter | Qt::AlignLeft,
		     Qt::white, false);
		p.setFont(font(14, QFont::DemiBold));
		text(p, QRectF(row.left() + 236, row.top(), 140, row.height()), pitch.speed, Qt::AlignVCenter | Qt::AlignLeft,
		     QColor(255, 255, 255, 190), false);
		p.setFont(fit(pitch.call_text, row.width() - 386, 14, QFont::Bold));
		text(p, QRectF(row.left() + 380, row.top(), row.width() - 390, row.height()), pitch.call_text,
		     Qt::AlignVCenter | Qt::AlignRight, call_color(pitch.call).lighter(130), false);
	}
	if (!v.at_bat_result.isEmpty()) {
		const QRectF result(list.left(), list.bottom() - 54, list.width(), 50);
		p.fillPath(rounded(result, 10), QColor(250, 204, 21, 40));
		p.setFont(fit(v.at_bat_result, result.width() - 24, 17, QFont::Bold));
		text(p, result.adjusted(12, 0, -12, 0), v.at_bat_result, Qt::AlignVCenter | Qt::AlignLeft, Qt::white, false);
	}
	if (v.replay)
		live_pill(p, QPointF(24 + 440 / 2.0, 92), 26, v); // over the zone
}

// --- the other panels ---------------------------------------------------------

void kind_icon(QPainter &p, const FeedLine &line, const QPointF &c, qreal r, const QColor &team)
{
	p.save();
	auto badge = [&](const QColor &fill, const QString &label, const QColor &ink) {
		p.setPen(Qt::NoPen);
		p.setBrush(fill);
		p.drawEllipse(c, r * 1.2, r * 1.2);
		p.setFont(font(r * (label.size() > 1 ? 0.85 : 1.05), QFont::Black));
		p.setPen(ink);
		p.drawText(QRectF(c.x() - r * 1.4, c.y() - r * 1.2, r * 2.8, r * 2.4), Qt::AlignCenter, label);
	};
	switch (line.outcome) {
	case Outcome::HomeRun:
		badge(QColor(250, 204, 21), QStringLiteral("HR"), kInk);
		break;
	case Outcome::Triple:
		badge(team.lighter(115), QStringLiteral("3B"), Qt::white);
		break;
	case Outcome::Double:
		badge(team.lighter(115), QStringLiteral("2B"), Qt::white);
		break;
	case Outcome::Single:
		badge(team.lighter(115), QStringLiteral("1B"), Qt::white);
		break;
	case Outcome::Walk:
	case Outcome::HitByPitch:
		badge(QColor(34, 197, 94), QStringLiteral("BB"), Qt::white);
		break;
	case Outcome::Strikeout:
		badge(QColor(239, 68, 68), QStringLiteral("K"), Qt::white);
		break;
	case Outcome::Error:
		badge(QColor(249, 115, 22), QStringLiteral("E"), Qt::white);
		break;
	case Outcome::Out:
	case Outcome::Sacrifice:
	case Outcome::FieldersChoice:
		p.setPen(QPen(team.lighter(150), 2.4));
		p.setBrush(Qt::NoBrush);
		p.drawEllipse(c, r * 0.9, r * 0.9);
		break;
	default:
		if (line.kind == PlayKind::InningStart || line.kind == PlayKind::InningEnd) {
			p.setPen(Qt::NoPen);
			p.setBrush(QColor(255, 255, 255, 200));
			p.drawRect(QRectF(c.x() - r * 0.55, c.y() - r * 0.7, r * 0.38, r * 1.4));
			p.drawRect(QRectF(c.x() + r * 0.17, c.y() - r * 0.7, r * 0.38, r * 1.4));
		} else if (line.kind == PlayKind::Lineup) {
			p.setPen(QPen(QColor(34, 197, 94), 2.6, Qt::SolidLine, Qt::RoundCap));
			p.drawLine(c + QPointF(-r * 0.45, r * 0.7), c + QPointF(-r * 0.45, -r * 0.7));
			p.drawLine(c + QPointF(-r * 0.45, -r * 0.7), c + QPointF(-r * 0.85, -r * 0.25));
			p.setPen(QPen(QColor(239, 68, 68), 2.6, Qt::SolidLine, Qt::RoundCap));
			p.drawLine(c + QPointF(r * 0.45, -r * 0.7), c + QPointF(r * 0.45, r * 0.7));
			p.drawLine(c + QPointF(r * 0.45, r * 0.7), c + QPointF(r * 0.85, r * 0.25));
		} else {
			p.setPen(Qt::NoPen);
			p.setBrush(QColor(255, 255, 255, 120));
			p.drawEllipse(c, r * 0.3, r * 0.3);
		}
		break;
	}
	p.restore();
}

void paint_feed(QPainter &p, const PanelView &v)
{
	const QSize size = panel_natural_size(PanelContent::Feed, v.rows ? v.rows : v.feed.size());
	const QRectF body(0, 0, size.width(), size.height());
	p.fillPath(rounded(body, 16), kPanel);
	contained(p, v.home.logo, QRectF(18, 12, 34, 34));
	contained(p, v.away.logo, QRectF(body.right() - 52, 12, 34, 34));
	p.setFont(font(20, QFont::Black, 1));
	const QString title = v.home.score.isEmpty() ? v.feed_title
						     : v.home.abbreviation + QStringLiteral("  ") + v.home.score +
							       QStringLiteral(" - ") + v.away.score + QStringLiteral("  ") +
							       v.away.abbreviation;
	text(p, QRectF(60, 8, body.width() - 120, 42), title, Qt::AlignCenter, Qt::white);
	live_pill(p, QPointF(body.center().x(), 58), 18, v);
	const qreal top = 74, row_h = 78;
	for (size_t i = 0; i < v.feed.size(); ++i) {
		const FeedLine &line = v.feed[i];
		const QRectF row(12, top + row_h * i, body.width() - 24, row_h - 6);
		const QColor team = line.side > 0 ? team_tone(v.home.color) : line.side < 0 ? team_tone(v.away.color)
											      : QColor(90, 96, 112);
		p.save();
		p.setOpacity(i == 0 ? 1.0 : std::max(0.45, 0.92 - 0.09 * i));
		p.fillPath(rounded(row, 10), i == 0 ? QColor(255, 255, 255, 26) : QColor(255, 255, 255, 10));
		p.fillRect(QRectF(row.left(), row.top() + 8, 4, row.height() - 16), team);
		kind_icon(p, line, QPointF(row.left() + 40, row.top() + 24), 11, team);
		p.setFont(fit(line.clock, 66, 14, QFont::Black));
		text(p, QRectF(row.left() + 7, row.top() + 40, 66, 22), line.clock, Qt::AlignCenter, QColor(255, 255, 255, 200),
		     false);
		QFont body_font = font(i == 0 ? 17 : 15, i == 0 ? QFont::DemiBold : QFont::Medium);
		p.setFont(body_font);
		const QRectF text_rect(row.left() + 82, row.top() + 4, row.width() - 92, row.height() - 8);
		p.setPen(Qt::white);
		p.drawText(text_rect, Qt::AlignVCenter | Qt::AlignLeft | Qt::TextWordWrap,
			   QFontMetricsF(body_font).elidedText(line.text, Qt::ElideRight, text_rect.width() * 2.6));
		p.restore();
	}
}

void paint_stats(QPainter &p, const PanelView &v)
{
	header(p, QRectF(0, 0, kW, 84), v);
	const QRectF body(0, 96, kW, 64.0 * std::max<size_t>(v.stats.size(), 1) + 24);
	p.fillPath(rounded(body, 16), kPanel);
	const qreal row_h = 64;
	for (size_t i = 0; i < v.stats.size(); ++i) {
		const StatRow &s = v.stats[i];
		const QRectF row(40, body.top() + 12 + row_h * i, kW - 80, row_h);
		// "41%  (39/79)": the share big, the made/attempted after it smaller.
		auto value = [&](const QString &v, bool right) {
			const QRectF r = right ? QRectF(row.right() - 280, row.top(), 280, 34) : QRectF(row.left(), row.top(), 280, 34);
			const qsizetype cut = v.indexOf(QStringLiteral("  ("));
			const QString big = cut < 0 ? v : v.left(cut), small = cut < 0 ? QString() : v.mid(cut + 2);
			const QFont big_font = font(26, QFont::Black), small_font = font(17, QFont::DemiBold);
			const qreal bw = QFontMetricsF(big_font).horizontalAdvance(big) + 8;
			const qreal sw = QFontMetricsF(small_font).horizontalAdvance(small);
			const qreal x = right ? r.right() - bw - sw : r.left();
			p.setFont(big_font);
			text(p, QRectF(x, r.top(), bw, r.height()), big, Qt::AlignLeft | Qt::AlignVCenter, Qt::white);
			p.setFont(small_font);
			text(p, QRectF(x + bw, r.top() + 2, sw + 2, r.height()), small, Qt::AlignLeft | Qt::AlignVCenter,
			     QColor(255, 255, 255, 160), false);
		};
		value(s.home, false);
		value(s.away, true);
		p.setFont(font(17, QFont::DemiBold, 1.5));
		text(p, QRectF(row.left() + 280, row.top(), row.width() - 560, 34), s.label.toUpper(), Qt::AlignCenter,
		     QColor(255, 255, 255, 190), false);
		const QRectF bar(row.left(), row.top() + 40, row.width(), 10);
		p.fillPath(rounded(bar, 5), QColor(255, 255, 255, 30));
		const qreal gap = 6;
		const qreal hw = (bar.width() - gap) * std::clamp(s.home_share, 0.0, 1.0);
		const qreal aw = bar.width() - gap - hw;
		const bool home_leads = s.home_share > 0.5, away_leads = s.home_share < 0.5;
		p.fillPath(rounded(QRectF(bar.left(), bar.top(), hw, bar.height()), 5),
			   home_leads ? team_tone(v.home.color).lighter(115) : alpha(team_tone(v.home.color), 150));
		p.fillPath(rounded(QRectF(bar.right() - aw, bar.top(), aw, bar.height()), 5),
			   away_leads ? team_tone(v.away.color).lighter(115) : alpha(team_tone(v.away.color), 150));
	}
}

// Line score: a row per team, a column per inning, then runs, hits and errors.
void paint_linescore(QPainter &p, const PanelView &v)
{
	const QRectF body(0, 0, kW, 214);
	p.fillPath(rounded(body, 16), kPanel);
	const size_t n = std::max<size_t>(v.inning_names.size(), 9);
	const qreal name_w = 300, totals_w = 210;
	const qreal col_w = (body.width() - name_w - totals_w - 30) / n;
	const qreal head_h = 50, row_h = 76;
	p.setFont(font(15, QFont::Bold, 1));
	for (size_t i = 0; i < n; ++i) {
		const QString label = i < v.inning_names.size() ? v.inning_names[i] : QString::number(i + 1);
		text(p, QRectF(name_w + col_w * i, 6, col_w, head_h - 6), label, Qt::AlignCenter, QColor(255, 255, 255, 150),
		     false);
	}
	const QString totals[3] = {v.runs_label, v.hits_label, v.errors_label};
	const qreal tx0 = body.right() - totals_w - 16;
	for (int k = 0; k < 3; ++k)
		text(p, QRectF(tx0 + 70 * k, 6, 70, head_h - 6), totals[k], Qt::AlignCenter, QColor(255, 255, 255, 190), false);
	for (int side = 0; side < 2; ++side) {
		const bool home = side == 1; // the away team bats first, on top
		const PanelTeam &team = home ? v.home : v.away;
		const auto &innings = home ? v.home_innings : v.away_innings;
		const QRectF row(10, head_h + row_h * side, body.width() - 20, row_h - 6);
		p.fillPath(rounded(row, 10), QColor(255, 255, 255, side ? 18 : 10));
		p.fillRect(QRectF(row.left(), row.top() + 10, 5, row.height() - 20), team_tone(team.color));
		contained(p, team.logo, QRectF(row.left() + 18, row.top() + 8, row.height() - 16, row.height() - 16));
		const qreal x = row.left() + 18 + row.height();
		p.setFont(fit(team.abbreviation.isEmpty() ? team.name.toUpper() : team.abbreviation, name_w - x - 10, 24,
			      QFont::Black, 0.5));
		text(p, QRectF(x, row.top() + 4, name_w - x - 10, row.height() * 0.6),
		     team.abbreviation.isEmpty() ? team.name.toUpper() : team.abbreviation, Qt::AlignLeft | Qt::AlignVCenter,
		     Qt::white);
		p.setFont(font(13, QFont::DemiBold));
		text(p, QRectF(x, row.top() + row.height() * 0.56, name_w - x - 10, row.height() * 0.38),
		     home ? v.home_record : v.away_record, Qt::AlignLeft | Qt::AlignVCenter, QColor(255, 255, 255, 150), false);
		p.setFont(font(24, QFont::Bold));
		for (size_t i = 0; i < innings.size() && i < n; ++i)
			text(p, QRectF(name_w + col_w * i, row.top(), col_w, row.height()), innings[i], Qt::AlignCenter,
			     QColor(255, 255, 255, 220), false);
		const QRectF runs(tx0 + 4, row.top() + 8, 62, row.height() - 16);
		p.fillPath(rounded(runs, 10), team_tone(team.color));
		p.setFont(font(30, QFont::Black));
		text(p, runs, team.score.isEmpty() ? QStringLiteral("0") : team.score, Qt::AlignCenter, Qt::white);
		p.setFont(font(26, QFont::Bold));
		text(p, QRectF(tx0 + 70, row.top(), 70, row.height()), home ? v.home_hits : v.away_hits, Qt::AlignCenter,
		     Qt::white, false);
		text(p, QRectF(tx0 + 140, row.top(), 70, row.height()), home ? v.home_errors : v.away_errors, Qt::AlignCenter,
		     Qt::white, false);
	}
}

// The home team's chance to win through the game, or the lead when there is no chance.
void paint_win_probability(QPainter &p, const PanelView &v)
{
	const QRectF body(0, 0, kW, 200);
	p.fillPath(rounded(body, 16), kPanel);
	p.setFont(font(15, QFont::Black, 2));
	text(p, QRectF(24, 8, 600, 30), v.chance_title.toUpper(), Qt::AlignLeft | Qt::AlignVCenter, QColor(255, 255, 255, 190),
	     false);
	const QRectF plot(120, 46, body.width() - 150, body.height() - 62);
	const qreal mid = plot.center().y();
	const QColor home = team_tone(v.home.color).lighter(120), away = team_tone(v.away.color).lighter(120);
	contained(p, v.home.logo, QRectF(20, plot.top(), 40, plot.height() / 2 - 4));
	contained(p, v.away.logo, QRectF(20, mid + 4, 40, plot.height() / 2 - 4));
	p.setFont(font(18, QFont::Black));
	text(p, QRectF(62, plot.top(), 56, plot.height() / 2 - 4), v.home_chance, Qt::AlignCenter, Qt::white, false);
	text(p, QRectF(62, mid + 4, 56, plot.height() / 2 - 4), v.away_chance, Qt::AlignCenter, Qt::white, false);
	p.save();
	p.setPen(QPen(QColor(255, 255, 255, 50), 1, Qt::DashLine));
	p.drawLine(QPointF(plot.left(), mid), QPointF(plot.right(), mid));
	p.restore();
	if (!v.chance.empty()) {
		const size_t n = v.chance.size();
		const size_t span = std::max(n, v.chance_span);
		auto point = [&](size_t i) {
			const qreal x = plot.left() + plot.width() * (span > 1 ? qreal(i) / (span - 1) : 0);
			return QPointF(x, plot.bottom() - plot.height() * std::clamp(v.chance[i], 0.0, 1.0));
		};
		// Fill above the middle in the home color, below it in the away one.
		for (int side = 0; side < 2; ++side) {
			QPainterPath area;
			area.moveTo(plot.left(), mid);
			for (size_t i = 0; i < n; ++i) {
				QPointF pt = point(i);
				pt.setY(side == 0 ? std::min(pt.y(), mid) : std::max(pt.y(), mid));
				area.lineTo(pt);
			}
			area.lineTo(point(n - 1).x(), mid);
			area.closeSubpath();
			p.fillPath(area, alpha(side == 0 ? home : away, 120));
		}
		QPainterPath line;
		line.moveTo(point(0));
		for (size_t i = 1; i < n; ++i)
			line.lineTo(point(i));
		p.save();
		p.setPen(QPen(Qt::white, 2.4));
		p.setBrush(Qt::NoBrush);
		p.drawPath(line);
		p.setPen(Qt::NoPen);
		p.setBrush(Qt::white);
		p.drawEllipse(point(n - 1), 5, 5);
		p.restore();
	} else if (v.lead.size() > 1) {
		int most = 1;
		for (int lead : v.lead)
			most = std::max(most, std::abs(lead));
		const size_t n = v.lead.size();
		const qreal step = plot.width() / std::max(n, v.chance_span);
		for (size_t i = 0; i < n; ++i) {
			const int lead = v.lead[i];
			if (lead == 0)
				continue;
			const qreal h = plot.height() / 2 * std::abs(lead) / most;
			p.fillRect(QRectF(plot.left() + step * i, lead > 0 ? mid - h : mid, std::max<qreal>(step * 0.8, 1), h),
				   lead > 0 ? home : away);
		}
	}
	if (v.replay)
		live_pill(p, QPointF(body.right() - 24 - pill_width(p, 22, v) / 2, 23), 22, v);
}

void paint_table(QPainter &p, const PanelView &v)
{
	const qreal row_h = 46, top = 64;
	const QRectF body(0, 0, kW * 0.62, top + row_h * v.table.size() + 14);
	p.fillPath(rounded(body, 16), kPanel);
	p.setFont(fit(v.table_title.toUpper(), body.width() * 0.5, 22, QFont::Black, 1.5));
	text(p, QRectF(24, 8, body.width() * 0.5, 48), v.table_title.toUpper(), Qt::AlignLeft | Qt::AlignVCenter, Qt::white);
	const qreal cols[5] = {0.6, 0.68, 0.77, 0.86, 0.95};
	p.setFont(font(15, QFont::Bold, 1));
	for (int c = 0; c < 5; ++c)
		text(p, QRectF(body.width() * cols[c] - 34, 8, 68, 48), v.table_header[c], Qt::AlignCenter,
		     QColor(255, 255, 255, 150), false);
	for (size_t i = 0; i < v.table.size(); ++i) {
		const TableRow &r = v.table[i];
		const QRectF row(10, top + row_h * i, body.width() - 20, row_h);
		if (r.highlighted)
			p.fillPath(rounded(row.adjusted(0, 2, 0, -2), 8), QColor(255, 255, 255, 34));
		else if (i % 2)
			p.fillRect(row.adjusted(0, 2, 0, -2), QColor(255, 255, 255, 8));
		p.setFont(font(18, QFont::Bold));
		text(p, QRectF(row.left() + 10, row.top(), 34, row.height()), r.rank, Qt::AlignCenter, Qt::white, false);
		contained(p, r.logo, QRectF(row.left() + 50, row.top() + 7, row.height() - 14, row.height() - 14));
		p.setFont(font(19, r.highlighted ? QFont::Black : QFont::DemiBold));
		text(p, QRectF(row.left() + 50 + row.height(), row.top(), body.width() * cols[0] - 110 - row.height(), row.height()),
		     r.name, Qt::AlignVCenter | Qt::AlignLeft, Qt::white, false);
		const QString values[5] = {r.wins, r.losses, r.pct, r.games_behind, r.streak};
		for (int c = 0; c < 5; ++c) {
			p.setFont(font(18, c == 2 ? QFont::Black : QFont::Medium));
			text(p, QRectF(body.width() * cols[c] - 34, row.top(), 68, row.height()), values[c], Qt::AlignCenter,
			     c == 2 ? QColor(Qt::white) : QColor(255, 255, 255, 210), false);
		}
	}
}

void paint_round(QPainter &p, const PanelView &v)
{
	const QSize size = panel_natural_size(PanelContent::Round, v.rows ? v.rows : v.round.size());
	const QRectF body(0, 0, size.width(), size.height());
	p.fillPath(rounded(body, 16), kPanel);
	p.setFont(fit(v.round_title.toUpper(), body.width() - 48, 22, QFont::Black, 1.5));
	text(p, QRectF(24, 8, body.width() - 48, 48), v.round_title.toUpper(), Qt::AlignLeft | Qt::AlignVCenter, Qt::white);
	const qreal row_h = 60, top = 64;
	for (size_t i = 0; i < v.round.size(); ++i) {
		const RoundRow &r = v.round[i];
		const QRectF row(10, top + row_h * i, body.width() - 20, row_h - 6);
		p.fillPath(rounded(row, 10), r.highlighted ? QColor(255, 255, 255, 34) : QColor(255, 255, 255, 10));
		const qreal cx = row.center().x();
		const QRectF score(cx - 52, row.top() + 6, 104, row.height() * 0.6);
		p.fillPath(rounded(score, 8), r.live ? QColor(225, 29, 46, 220) : QColor(40, 44, 58));
		p.setFont(font(20, QFont::Black));
		text(p, score, r.center, Qt::AlignCenter, Qt::white, false);
		p.setFont(font(12, QFont::Bold, 0.5));
		text(p, QRectF(score.left() - 10, score.bottom(), score.width() + 20, row.bottom() - score.bottom()), r.status,
		     Qt::AlignCenter, r.live ? QColor(252, 165, 165) : QColor(255, 255, 255, 160), false);
		contained(p, r.home_logo, QRectF(score.left() - 46, row.top() + 10, 34, row.height() - 20));
		contained(p, r.away_logo, QRectF(score.right() + 12, row.top() + 10, 34, row.height() - 20));
		p.setFont(fit(r.home, score.left() - 60 - row.left() - 10, 18, QFont::DemiBold));
		text(p, QRectF(row.left() + 10, row.top(), score.left() - 60 - row.left() - 10, row.height()), r.home,
		     Qt::AlignVCenter | Qt::AlignRight, Qt::white, false);
		p.setFont(fit(r.away, row.right() - 10 - (score.right() + 58), 18, QFont::DemiBold));
		text(p, QRectF(score.right() + 58, row.top(), row.right() - 10 - (score.right() + 58), row.height()), r.away,
		     Qt::AlignVCenter | Qt::AlignLeft, Qt::white, false);
	}
}

} // namespace

QSize panel_natural_size(PanelContent content, size_t rows)
{
	rows = std::max<size_t>(rows, 1);
	switch (content) {
	case PanelContent::Field:
		return {1000, 682};
	case PanelContent::StrikeZone:
		return {1000, 560};
	case PanelContent::Feed:
		return {560, static_cast<int>(74 + 78 * rows + 8)};
	case PanelContent::Stats:
		return {1000, 96 + 64 * 8 + 24};
	case PanelContent::Linescore:
		return {1000, 214};
	case PanelContent::WinProbability:
		return {1000, 200};
	case PanelContent::Table:
		return {620, static_cast<int>(64 + 46 * rows + 14)};
	case PanelContent::Round:
		return {620, static_cast<int>(64 + 60 * rows + 8)};
	}
	return {1000, 682};
}

QImage paint_panel(const PanelView &view, QSize size)
{
	QImage image(size, QImage::Format_ARGB32_Premultiplied);
	image.fill(Qt::transparent);
	if (size.isEmpty())
		return image;
	size_t rows = view.table.size();
	if (view.content == PanelContent::Feed)
		rows = view.feed.size();
	else if (view.content == PanelContent::Round)
		rows = view.round.size();
	if (view.rows > 0)
		rows = view.rows;
	const QSize natural = panel_natural_size(view.content, rows);
	QPainter p(&image);
	p.setRenderHints(QPainter::Antialiasing | QPainter::TextAntialiasing | QPainter::SmoothPixmapTransform);
	p.scale(qreal(size.width()) / natural.width(), qreal(size.height()) / natural.height());

	if (!view.has_data) {
		const QRectF r(natural.width() / 2.0 - 280, natural.height() / 2.0 - 36, 560, 72);
		p.fillPath(rounded(r, 36), kPanel);
		p.setFont(font(24, QFont::DemiBold));
		text(p, r, view.message, Qt::AlignCenter, Qt::white);
		return image;
	}
	switch (view.content) {
	case PanelContent::Field:
		paint_field(p, view);
		break;
	case PanelContent::StrikeZone:
		paint_strike_zone(p, view);
		break;
	case PanelContent::Feed:
		paint_feed(p, view);
		break;
	case PanelContent::Stats:
		paint_stats(p, view);
		break;
	case PanelContent::Linescore:
		paint_linescore(p, view);
		break;
	case PanelContent::WinProbability:
		paint_win_probability(p, view);
		break;
	case PanelContent::Table:
		paint_table(p, view);
		break;
	case PanelContent::Round:
		paint_round(p, view);
		break;
	}
	return image;
}

} // namespace dscore::render
