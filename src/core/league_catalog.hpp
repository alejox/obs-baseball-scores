// Pure core: no OBS, no Qt.
#pragma once

#include <string>
#include <vector>

namespace dscore {

struct League {
	const char *slug;    // ESPN league id: "mlb"
	const char *name;    // "MLB"
	const char *country; // ESPN country code for the flag ("usa"); empty for international competitions
	const char *espn_id; // ESPN's numeric league id ("10"), as in event uids "s:1~l:10~e:..."
	const char *logo;    // league logo for dark backgrounds
	// Extra scoreboard query, when a league needs one.
	const char *query = "";
	// Listed day by day: a month of college games is thousands of them.
	bool daily = false;
};

// Pseudo league: every game of the catalog leagues today.
inline constexpr const char *kAllLeagues = "all";

// The leagues offered in the source properties, in display order.
const std::vector<League> &league_catalog();

// nullptr when the slug is not in the catalog.
const League *find_league(const std::string &slug);

// nullptr when no catalog league has this ESPN id.
const League *find_league_by_espn_id(const std::string &espn_id);

// ESPN's flag image for a country code: ".../countries/500/esp.png". Empty for an empty code.
std::string country_flag_url(const std::string &country);

} // namespace dscore
