#include "core/narration.hpp"

#include <cstdio>
#include <regex>
#include <utility>
#include <vector>

namespace dscore {
namespace {

std::string squash(const std::string &text)
{
	std::string out;
	bool space = false;
	for (char c : text) {
		if (c == '\n' || c == '\r' || c == '\t' || c == ' ') {
			space = true;
			continue;
		}
		if (space && !out.empty())
			out += ' ';
		space = false;
		out += c;
	}
	return out;
}

// Where a ball went: "to left center" -> "al jardín izquierdo-central".
std::string place(std::string where)
{
	std::string depth;
	if (where.rfind("shallow ", 0) == 0) {
		depth = " corto";
		where.erase(0, 8);
	} else if (where.rfind("deep ", 0) == 0) {
		depth = " profundo";
		where.erase(0, 5);
	}
	static const std::vector<std::pair<const char *, const char *>> places = {
		{"left center", "al jardín izquierdo-central"},
		{"right center", "al jardín derecho-central"},
		{"left", "al jardín izquierdo"},
		{"center", "al jardín central"},
		{"right", "al jardín derecho"},
		{"first", "a primera base"},
		{"second", "a segunda base"},
		{"third", "a tercera base"},
		{"shortstop", "al campocorto"},
		{"pitcher", "al lanzador"},
		{"catcher", "al receptor"},
	};
	for (const auto &[en, es] : places) {
		if (where == en)
			return es + depth;
	}
	return {};
}

// A base or a fielder on its own: "second" -> "segunda".
std::string base(const std::string &which)
{
	static const std::vector<std::pair<const char *, const char *>> bases = {
		{"first", "primera"}, {"second", "segunda"}, {"third", "tercera"}, {"home", "home"},
	};
	for (const auto &[en, es] : bases) {
		if (which == en)
			return es;
	}
	return {};
}

std::string fielder(const std::string &who)
{
	static const std::vector<std::pair<const char *, const char *>> fielders = {
		{"pitcher", "el lanzador"},         {"catcher", "el receptor"},
		{"first baseman", "el primera base"}, {"second baseman", "el segunda base"},
		{"third baseman", "el tercera base"}, {"shortstop", "el campocorto"},
		{"left fielder", "el jardinero izquierdo"}, {"center fielder", "el jardinero central"},
		{"right fielder", "el jardinero derecho"},
	};
	for (const auto &[en, es] : fielders) {
		if (who == en)
			return es;
	}
	return {};
}

// "second to shortstop to first" -> "segunda, campocorto y primera"
std::optional<std::string> relay(const std::string &text)
{
	static const std::regex step(R"(^(?:(first|second|third|shortstop|pitcher|catcher|left|center|right) )?to (first|second|third|shortstop|pitcher|catcher|left|center|right)(?: to (first|second|third|shortstop|pitcher|catcher|left|center|right))*$|^(first|second|third|shortstop|pitcher|catcher|left|center|right)(?: to (first|second|third|shortstop|pitcher|catcher|left|center|right))+$)");
	if (!std::regex_match(text, step))
		return std::nullopt;
	static const std::vector<std::pair<const char *, const char *>> names = {
		{"first", "primera"}, {"second", "segunda"}, {"third", "tercera"}, {"shortstop", "campocorto"},
		{"pitcher", "lanzador"}, {"catcher", "receptor"}, {"left", "izquierdo"}, {"center", "central"}, {"right", "derecho"},
	};
	std::vector<std::string> parts;
	size_t from = 0;
	while (from <= text.size()) {
		const size_t to = text.find(" to ", from);
		const std::string word = text.substr(from, to == std::string::npos ? std::string::npos : to - from);
		for (const auto &[en, es] : names) {
			if (word == en)
				parts.push_back(es);
		}
		if (to == std::string::npos)
			break;
		from = to + 4;
	}
	std::string out = "jugada de ";
	for (size_t i = 0; i < parts.size(); ++i)
		out += (i == 0 ? "" : i + 1 == parts.size() ? " a " : " a ") + parts[i];
	return out;
}

std::string metres(const std::string &feet)
{
	char buf[32];
	std::snprintf(buf, sizeof buf, "%d m", static_cast<int>(std::atoi(feet.c_str()) * 0.3048 + 0.5));
	return buf;
}

// One clause of a play: the batter's result, a runner's move or a substitution.
std::optional<std::string> clause(const std::string &text)
{
	std::smatch m;
	static const std::regex hit(R"(^(.+?) (singled|doubled|tripled) to (.+)$)");
	if (std::regex_match(text, m, hit)) {
		const std::string where = place(m[3].str());
		if (where.empty())
			return std::nullopt;
		const char *what = m[2] == "singled" ? "Sencillo" : m[2] == "doubled" ? "Doble" : "¡Triple";
		return std::string(what) + " de " + m[1].str() + " " + where + (m[2] == "tripled" ? "!" : "");
	}
	static const std::regex homer(R"(^(.+?) homered to (.+?)(?: \((\d+) feet\))?$)");
	if (std::regex_match(text, m, homer)) {
		const std::string where = place(m[2].str());
		if (where.empty())
			return std::nullopt;
		return "¡JONRÓN de " + m[1].str() + " " + where + (m[3].matched ? " (" + metres(m[3].str()) + ")" : "") + "!";
	}
	static const std::regex homer_bare(R"(^(.+?) homered$)");
	if (std::regex_match(text, m, homer_bare))
		return "¡JONRÓN de " + m[1].str() + "!";
	static const std::regex ground_rule(R"(^(.+?) hit a ground rule double(?: to (.+))?$)");
	if (std::regex_match(text, m, ground_rule))
		return "Doble por regla de " + m[1].str() + (m[2].matched ? " " + place(m[2].str()) : std::string());
	static const std::regex infield(R"(^(.+?) reached on (infield|bunt) single to (.+)$)");
	if (std::regex_match(text, m, infield))
		return std::string(m[2] == "bunt" ? "Toque de bola y sencillo de " : "Sencillo dentro del cuadro de ") +
		       m[1].str() + ", " + place(m[3].str());
	static const std::regex strikeout(R"(^(.+?) struck out (swinging|looking)$)");
	if (std::regex_match(text, m, strikeout))
		return "Ponche " + std::string(m[2] == "swinging" ? "tirándole" : "sin tirarle") + " a " + m[1].str();
	static const std::regex strikeout_bunt(R"(^(.+?) struck out bunting foul$)");
	if (std::regex_match(text, m, strikeout_bunt))
		return "Ponche a " + m[1].str() + " con toque de foul";
	static const std::regex strikeout_bare(R"(^(.+?) struck out$)");
	if (std::regex_match(text, m, strikeout_bare))
		return "Ponche a " + m[1].str();
	static const std::regex walk(R"(^(.+?) (intentionally )?walked$)");
	if (std::regex_match(text, m, walk))
		return std::string(m[2].matched ? "Base por bolas intencional" : "Base por bolas") + " para " + m[1].str();
	static const std::regex hbp(R"(^(.+?) hit by pitch$)");
	if (std::regex_match(text, m, hbp))
		return "Golpeado por el lanzamiento: " + m[1].str();
	static const std::regex out(R"(^(.+?) (?:(bunt) )?(grounded|flied|lined|popped|fouled) out to (.+)$)");
	if (std::regex_match(text, m, out)) {
		const std::string where = place(m[4].str());
		if (where.empty())
			return std::nullopt;
		static const std::vector<std::pair<const char *, const char *>> kinds = {
			{"grounded", "rodado"}, {"flied", "elevado"}, {"lined", "línea"}, {"popped", "elevado corto"},
			{"fouled", "elevado de foul"}};
		std::string kind;
		for (const auto &[en, es] : kinds) {
			if (m[3] == en)
				kind = es;
		}
		return m[1].str() + " es out con " + (m[2].matched ? "toque y " : "") + kind + " " + where;
	}
	static const std::regex into_dp(R"(^(.+?) (grounded|lined|flied|popped|hit) into (double|triple) play(?: to (.+))?$)");
	if (std::regex_match(text, m, into_dp))
		return m[1].str() + " batea para " + (m[3] == "double" ? "doble play" : "triple play");
	static const std::regex choice(R"(^(.+?) (?:grounded|reached|bunted) (?:into|on) fielder's choice(?: to (.+))?$)");
	if (std::regex_match(text, m, choice))
		return m[1].str() + " llega en jugada de selección" + (m[2].matched ? " " + place(m[2].str()) : std::string());
	static const std::regex sacrifice(R"(^(.+?) hit sacrifice (fly|bunt) to (.+)$)");
	if (std::regex_match(text, m, sacrifice))
		return std::string(m[2] == "fly" ? "Elevado de sacrificio de " : "Toque de sacrificio de ") + m[1].str() + " " +
		       place(m[3].str());
	static const std::regex error_by(R"(^(.+?) (?:reached|safe at (first|second|third|home)) on (?:(throwing|fielding) )?error(?: by (.+?)(?: (\S+ \S+|\S+))?)?$)");
	static const std::regex error_simple(R"(^(.+?) (?:reached on error|safe at (first|second|third|home) on error)$)");
	if (std::regex_match(text, m, error_simple))
		return m[1].str() + " se embasa por error";
	static const std::regex error_fielder(R"(^(.+?) (?:reached|safe at (first|second|third|home)) on (throwing |fielding )?error by (pitcher|catcher|first baseman|second baseman|third baseman|shortstop|left fielder|center fielder|right fielder)(?: .+)?$)");
	if (std::regex_match(text, m, error_fielder)) {
		const std::string where = m[2].matched ? " en " + base(m[2].str()) : std::string();
		return m[1].str() + " llega a salvo" + where + " por error " + (m[3] == "throwing " ? "de tiro de " : "de ") +
		       fielder(m[4].str());
	}
	(void)error_by;

	// Runners.
	static const std::regex scored_on(R"(^(.+?) scored on (?:(throwing|fielding) )?error(?: by (pitcher|catcher|first baseman|second baseman|third baseman|shortstop|left fielder|center fielder|right fielder)(?: .+)?)?$)");
	if (std::regex_match(text, m, scored_on))
		return "anota " + m[1].str() + " por error" + (m[3].matched ? " de " + fielder(m[3].str()) : std::string());
	static const std::regex scored_wild(R"(^(.+?) scored on (?:(.+?)'s? )?(wild pitch|passed ball|balk)(?: by .+)?$)");
	if (std::regex_match(text, m, scored_wild))
		return "anota " + m[1].str() + (m[3] == "wild pitch" ? " por lanzamiento descontrolado" : m[3] == "passed ball" ? " por passed ball" : " por balk");
	static const std::regex scored(R"(^(.+?) scored$)");
	if (std::regex_match(text, m, scored))
		return "anota " + m[1].str();
	static const std::regex advance_on(R"(^(.+?) to (second|third|home) on (?:a )?(wild pitch|passed ball|balk|fielder's indifference|error|throwing error|stolen base)(?: by (.+))?$)");
	if (std::regex_match(text, m, advance_on)) {
		static const std::vector<std::pair<const char *, const char *>> why = {
			{"wild pitch", "por lanzamiento descontrolado"}, {"passed ball", "por passed ball"}, {"balk", "por balk"},
			{"fielder's indifference", "por indiferencia defensiva"}, {"error", "por error"},
			{"throwing error", "por error de tiro"}, {"stolen base", "en el robo"}};
		std::string reason;
		for (const auto &[en, es] : why) {
			if (m[3] == en)
				reason = es;
		}
		return m[1].str() + " avanza a " + base(m[2].str()) + " " + reason;
	}
	static const std::regex advance(R"(^(.+?) to (second|third|home)$)");
	if (std::regex_match(text, m, advance))
		return m[1].str() + " avanza a " + base(m[2].str());
	static const std::regex stole(R"(^(.+?) stole (second|third|home)$)");
	if (std::regex_match(text, m, stole))
		return "¡" + m[1].str() + " se roba la " + base(m[2].str()) + "!";
	static const std::regex caught(R"(^(.+?) (?:picked off and )?caught stealing (second|third|home)$)");
	if (std::regex_match(text, m, caught))
		return m[1].str() + " es atrapado robando la " + base(m[2].str());
	static const std::regex picked(R"(^(.+?) picked off (first|second|third)$)");
	if (std::regex_match(text, m, picked))
		return m[1].str() + " es sorprendido en " + base(m[2].str());
	static const std::regex out_at(R"(^(.+?) (?:out|thrown out) at (first|second|third|home)$)");
	if (std::regex_match(text, m, out_at))
		return m[1].str() + " out en " + base(m[2].str());
	static const std::regex stretching(R"(^(.+?) out stretching at (second|third|home)$)");
	if (std::regex_match(text, m, stretching))
		return m[1].str() + " es out intentando llegar a " + base(m[2].str());
	static const std::regex doubled_off(R"(^(.+?) doubled off (first|second|third)$)");
	if (std::regex_match(text, m, doubled_off))
		return m[1].str() + " es doblado en " + base(m[2].str());
	static const std::regex safe(R"(^(.+?) safe at (first|second|third|home)$)");
	if (std::regex_match(text, m, safe))
		return m[1].str() + " llega a salvo a " + base(m[2].str());
	if (auto steps = relay(text))
		return steps;

	// Substitutions and reviews.
	static const std::regex relieved(R"(^(.+?) relieved (.+)$)");
	if (std::regex_match(text, m, relieved))
		return m[1].str() + " releva a " + m[2].str();
	static const std::regex pinch(R"(^(.+?) (hit|ran) for (.+)$)");
	if (std::regex_match(text, m, pinch))
		return m[1].str() + (m[2] == "hit" ? " batea de emergente por " : " corre por ") + m[3].str();
	static const std::regex position(R"(^(.+?) (?:in (left|center|right) field|at (first|second|third) base|at shortstop|catching|pitching|as designated hitter)$)");
	if (std::regex_match(text, m, position)) {
		std::string where;
		if (m[2].matched)
			where = m[2] == "left" ? "al jardín izquierdo" : m[2] == "center" ? "al jardín central" : "al jardín derecho";
		else if (m[3].matched)
			where = "a " + base(m[3].str()) + " base";
		else if (text.find("at shortstop") != std::string::npos)
			where = "al campocorto";
		else if (text.find("catching") != std::string::npos)
			where = "como receptor";
		else if (text.find("pitching") != std::string::npos)
			where = "como lanzador";
		else
			where = "como bateador designado";
		return m[1].str() + " entra " + where;
	}
	static const std::regex challenge(R"(^(.+?) challenged(?: \(.*?\))?: call on the field was (overturned|upheld|confirmed)$)");
	if (std::regex_match(text, m, challenge))
		return m[1].str() + " pide revisión: " + (m[2] == "overturned" ? "se revoca la decisión" : "se confirma la decisión");
	static const std::regex mound(R"(^(.+?) (?:mound visit|visits the mound)$)");
	if (std::regex_match(text, m, mound))
		return "Visita al montículo de " + m[1].str();
	return std::nullopt;
}

// "Bottom of the 5th inning", "Middle of the 5th inning", "End of the 9th inning".
std::optional<std::string> inning_line(const std::string &text)
{
	std::smatch m;
	static const std::regex inning(R"(^(Top|Bottom|Middle|End) of the (\d+)(?:st|nd|rd|th) inning$)");
	if (!std::regex_match(text, m, inning))
		return std::nullopt;
	const std::string n = m[2].str() + "ª";
	if (m[1] == "Top")
		return "Comienza la alta de la " + n + " entrada.";
	if (m[1] == "Bottom")
		return "Comienza la baja de la " + n + " entrada.";
	if (m[1] == "Middle")
		return "Mitad de la " + n + " entrada.";
	return "Fin de la " + n + " entrada.";
}

std::optional<std::string> narrate_one(std::string text);

} // namespace

std::optional<std::string> narrate_es(const std::string &raw)
{
	const std::string text = squash(raw);
	// Two sentences ("Adell walked. Rays challenged: ..."): split where both halves read; an
	// initial ("T. Hernández") never leaves a half that reads on its own.
	for (size_t at = text.find(". "); at != std::string::npos; at = text.find(". ", at + 2)) {
		const auto left = narrate_one(text.substr(0, at + 1));
		if (!left)
			continue;
		if (const auto right = narrate_es(text.substr(at + 2)))
			return *left + " " + *right;
	}
	return narrate_one(text);
}

namespace {

std::optional<std::string> narrate_one(std::string text)
{
	if (!text.empty() && text.back() == '.')
		text.pop_back();
	if (auto line = inning_line(text))
		return line;
	static const std::regex pitches_to(R"(^(.+?) pitches to (.+)$)");
	std::smatch m;
	if (std::regex_match(text, m, pitches_to))
		return m[1].str() + " lanza a " + m[2].str() + ".";
	if (text.rfind("- ", 0) == 0)
		text.erase(0, 2);

	// Clauses: ", " separates them, and " and " joins runners who scored together.
	std::vector<std::string> parts;
	size_t from = 0;
	while (true) {
		const size_t comma = text.find(", ", from);
		std::string piece = text.substr(from, comma == std::string::npos ? std::string::npos : comma - from);
		// "A scored and B scored"
		size_t and_at;
		while ((and_at = piece.find(" scored and ")) != std::string::npos) {
			parts.push_back(piece.substr(0, and_at + 7));
			piece.erase(0, and_at + 12);
		}
		parts.push_back(piece);
		if (comma == std::string::npos)
			break;
		from = comma + 2;
	}
	std::string out;
	for (size_t i = 0; i < parts.size(); ++i) {
		const std::optional<std::string> told = clause(parts[i]);
		if (!told)
			return std::nullopt;
		if (out.empty()) {
			out = *told;
			if (!out.empty() && out[0] >= 'a' && out[0] <= 'z')
				out[0] = static_cast<char>(out[0] - 'a' + 'A');
		} else if (out.back() == '!') {
			std::string next = *told;
			if (!next.empty() && next[0] >= 'a' && next[0] <= 'z')
				next[0] = static_cast<char>(next[0] - 'a' + 'A');
			out += " " + next;
		} else {
			out += ", " + *told;
		}
	}
	if (out.empty())
		return std::nullopt;
	if (out.back() != '!' && out.back() != '.')
		out += '.';
	return out;
}

} // namespace
} // namespace dscore
