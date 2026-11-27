#include "core/narration.hpp"

#include "fixtures.hpp"
#include "test_harness.hpp"

#include <sstream>
#include <string>

using namespace dscore;

namespace {
std::string es(const char *text)
{
	return narrate_es(text).value_or("<none>");
}
} // namespace

TEST_CASE(tells_the_plate_appearances)
{
	CHECK_EQ(es("Chourio struck out looking."), std::string("Ponche sin tirarle a Chourio."));
	CHECK_EQ(es("Bauers struck out swinging."), std::string("Ponche tirándole a Bauers."));
	CHECK_EQ(es("Yelich grounded out to shortstop."), std::string("Yelich es out con rodado al campocorto."));
	CHECK_EQ(es("Díaz flied out to center."), std::string("Díaz es out con elevado al jardín central."));
	CHECK_EQ(es("Caminero singled to center."), std::string("Sencillo de Caminero al jardín central."));
	CHECK_EQ(es("Ohtani homered to right center (412 feet)."),
		 std::string("¡JONRÓN de Ohtani al jardín derecho-central (126 m)!"));
	CHECK_EQ(es("Turner doubled to deep left center, Harper to third."),
		 std::string("Doble de Turner al jardín izquierdo-central profundo, Harper avanza a tercera."));
	CHECK_EQ(es("Soto walked."), std::string("Base por bolas para Soto."));
	CHECK_EQ(es("Betts hit sacrifice fly to right, Freeman scored."),
		 std::string("Elevado de sacrificio de Betts al jardín derecho, anota Freeman."));
}

TEST_CASE(tells_runners_substitutions_and_innings)
{
	CHECK_EQ(es("Adames grounded into double play, second to shortstop to first, Contreras out at second."),
		 std::string("Adames batea para doble play, jugada de segunda a campocorto a primera, Contreras out en segunda."));
	CHECK_EQ(es("Frelick stole second."), std::string("¡Frelick se roba la segunda!"));
	CHECK_EQ(es("Ortiz scored and Turang scored."), std::string("Anota Ortiz, anota Turang."));
	CHECK_EQ(es("Trevor Megill relieved Abner Uribe"), std::string("Trevor Megill releva a Abner Uribe."));
	CHECK_EQ(es("Top of the 1st inning"), std::string("Comienza la alta de la 1ª entrada."));
	CHECK_EQ(es("Middle of the 7th inning"), std::string("Mitad de la 7ª entrada."));
	CHECK_EQ(es("Drew Rasmussen pitches to Jackson Chourio"), std::string("Drew Rasmussen lanza a Jackson Chourio."));
	CHECK_EQ(es("Adell walked. Tampa Bay Rays challenged: call on the field was upheld."),
		 std::string("Base por bolas para Adell. Tampa Bay Rays pide revisión: se confirma la decisión."));
	CHECK_EQ(es("Ohtani homered to right center (428 feet), T. Hernández scored and Pages scored."),
		 std::string("¡JONRÓN de Ohtani al jardín derecho-central (130 m)! Anota T. Hernández, anota Pages."));
	CHECK(!narrate_es("Something the rules have never seen").has_value());
}

TEST_CASE(knows_almost_every_real_play)
{
	std::istringstream lines(test_harness::read_fixture("play_texts.txt"));
	std::string line;
	int total = 0, told = 0;
	while (std::getline(lines, line)) {
		if (line.empty())
			continue;
		++total;
		told += narrate_es(line).has_value();
	}
	CHECK(total > 1500);
	std::printf("narration: %d of %d plays (%.1f%%)\n", told, total, 100.0 * told / total);
	CHECK(told * 100 >= total * 95);
}
