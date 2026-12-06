#include "core/replay.hpp"

#include <algorithm>
#include <unordered_set>

namespace dscore {

bool replayable(const Play &play, ReplayFilter filter)
{
	if (play.kind != PlayKind::Result || play.text.empty())
		return false;
	switch (filter) {
	case ReplayFilter::All:
		return true;
	case ReplayFilter::Runs:
		return play.runs > 0;
	case ReplayFilter::Hits:
		return is_hit(play.outcome);
	case ReplayFilter::Strikeouts:
		return play.outcome == Outcome::Strikeout;
	}
	return false;
}

std::vector<int> replay_list(const std::vector<Play> &plays, ReplayFilter filter)
{
	std::vector<int> list;
	for (const Play &play : plays) {
		if (replayable(play, filter))
			list.push_back(play.sequence);
	}
	return list;
}

namespace {

long index_of(const std::vector<Play> &plays, int sequence)
{
	for (size_t i = 0; i < plays.size(); ++i) {
		if (plays[i].sequence == sequence)
			return static_cast<long>(i);
	}
	return -1;
}

} // namespace

int replay_step(const std::vector<Play> &plays, ReplayFilter filter, int current, ReplayStep step)
{
	const std::vector<int> list = replay_list(plays, filter);
	if (step == ReplayStep::Live || list.empty())
		return -1;
	// The plays are in game order; place `current` among them by that order, so a play
	// the filter hides still has a before and an after.
	const long here = current >= 0 ? index_of(plays, current) : -1;
	switch (step) {
	case ReplayStep::First:
		return list.front();
	case ReplayStep::Repeat:
		return current >= 0 && here >= 0 ? current : list.back();
	case ReplayStep::Previous: {
		if (current < 0 || here < 0)
			return list.back();
		int previous = -1;
		for (const int sequence : list) {
			if (index_of(plays, sequence) < here)
				previous = sequence;
		}
		return previous >= 0 ? previous : current;
	}
	case ReplayStep::Next:
		if (current < 0 || here < 0)
			return -1;
		for (const int sequence : list) {
			if (index_of(plays, sequence) > here)
				return sequence;
		}
		return -1;
	case ReplayStep::Live:
		break;
	}
	return -1;
}

const Play *find_play(const std::vector<Play> &plays, int sequence)
{
	const long i = index_of(plays, sequence);
	return i >= 0 ? &plays[static_cast<size_t>(i)] : nullptr;
}

GameDetails details_until(const GameDetails &details, int sequence)
{
	GameDetails cut = details;
	const long at = index_of(cut.plays, sequence);
	if (at < 0)
		return cut;
	cut.plays.erase(cut.plays.begin() + at + 1, cut.plays.end());
	// The win probability points of the plays that are left. Points that name no play
	// cannot be placed: the whole series stays then.
	if (cut.win_probability_plays.size() == cut.win_probability.size()) {
		std::unordered_set<std::string> kept;
		for (const Play &play : cut.plays) {
			if (!play.id.empty())
				kept.insert(play.id);
		}
		const bool placed = std::all_of(cut.win_probability_plays.begin(), cut.win_probability_plays.end(),
						[](const std::string &id) { return !id.empty(); });
		if (placed && !kept.empty()) {
			size_t keep = 0;
			for (size_t i = 0; i < cut.win_probability_plays.size(); ++i) {
				if (kept.count(cut.win_probability_plays[i]))
					keep = i + 1;
			}
			cut.win_probability.resize(keep);
			cut.win_probability_plays.resize(keep);
		}
	}
	return cut;
}

double game_position(const std::vector<Play> &plays, int sequence)
{
	const long at = index_of(plays, sequence);
	if (at < 0)
		return -1;
	const Play &play = plays[static_cast<size_t>(at)];
	if (play.inning <= 0)
		return 0;
	// The plays of the same half inning around it.
	size_t first = static_cast<size_t>(at), last = static_cast<size_t>(at);
	auto same = [&play](const Play &other) { return other.inning == play.inning && other.top == play.top; };
	while (first > 0 && same(plays[first - 1]))
		--first;
	while (last + 1 < plays.size() && same(plays[last + 1]))
		++last;
	const double half = (play.inning - 1) * 2.0 + (play.top ? 0.0 : 1.0);
	const double span = static_cast<double>(last - first + 1);
	return half + (static_cast<double>(static_cast<size_t>(at) - first) + 0.5) / span;
}

std::optional<int> RunReplayWatch::update(const std::string &event_id, const std::vector<Play> &plays)
{
	int newest = -1;
	for (const Play &play : plays) {
		if (play.kind == PlayKind::Result && play.runs > 0)
			newest = play.sequence;
	}
	if (event_id != event_ || !primed_) {
		event_ = event_id;
		primed_ = !event_id.empty();
		newest_ = newest;
		return std::nullopt;
	}
	if (newest < 0 || newest == newest_)
		return std::nullopt;
	// A summary that lost its last plays (a correction) is not a new run.
	const bool known = newest_ < 0 || find_play(plays, newest_) != nullptr;
	const int before = newest_;
	newest_ = newest;
	if (!known && before >= 0)
		return std::nullopt;
	return newest;
}

ReplayCursor ReplayChannel::get() const
{
	std::lock_guard lock(mutex_);
	return cursor_;
}

void ReplayChannel::show(const std::string &event_id, int sequence)
{
	std::lock_guard lock(mutex_);
	cursor_.event_id = event_id;
	cursor_.sequence = sequence;
	++cursor_.revision;
}

void ReplayChannel::set_options(double speed, bool badge)
{
	std::lock_guard lock(mutex_);
	cursor_.speed = std::clamp(speed, 0.25, 4.0);
	cursor_.badge = badge;
}

ReplayChannel &replay_channel()
{
	static ReplayChannel channel;
	return channel;
}

} // namespace dscore
