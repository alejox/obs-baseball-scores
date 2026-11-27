// Pure core: no OBS, no Qt. Tells a play of the ESPN feed in Spanish.
#pragma once

#include <optional>
#include <string>

namespace dscore {

// The play in Spanish, or nullopt when its wording is not one the rules know (the
// caller then shows the feed's English). Home run distances go in metres.
std::optional<std::string> narrate_es(const std::string &text);

} // namespace dscore
