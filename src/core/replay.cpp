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

int replay_step(const std::vector<Play> &plays, ReplayFilter filter, int current, ReplayStep step)
{
	const std::vector<int> list = replay_list(plays, filter);
	if (step == ReplayStep::Live || list.empty())
		return -1;
	// The plays are in game order; place `current` among them by that order, so a play
	// the filter hides still has a before and an after.
	auto position = [&plays](int sequence) -> long {
		for (size_t i = 0; i < plays.size(); ++i) {
			if (plays[i].sequence == sequence)
				return static_cast<long>(i);
		}
		return -1;
	};
	const long here = current >= 0 ? position(current) : -1;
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
			if (position(sequence) < here)
				previous = sequence;
		}
		return previous >= 0 ? previous : current;
	}
	case ReplayStep::Next:
		if (current < 0 || here < 0)
			return -1;
		for (const int sequence : list) {
			if (position(sequence) > here)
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
	for (const Play &play : plays) {
		if (play.sequence == sequence)
			return &play;
	}
	return nullptr;
}

GameDetails details_until(const GameDetails &details, int sequence)
{
	GameDetails cut = details;
	const auto play = std::find_if(cut.plays.begin(), cut.plays.end(),
				       [sequence](const Play &p) { return p.sequence == sequence; });
	if (play == cut.plays.end())
		return cut;
	cut.plays.erase(play + 1, cut.plays.end());
	// The win probability: its points up to the last one that names a kept play.
	if (cut.win_probability_plays.size() == cut.win_probability.size() && !cut.win_probability.empty()) {
		std::unordered_set<std::string> kept;
		for (const Play &p : cut.plays) {
			if (!p.id.empty())
				kept.insert(p.id);
		}
		size_t keep = 0;
		for (size_t i = 0; i < cut.win_probability_plays.size(); ++i) {
			if (kept.count(cut.win_probability_plays[i]))
				keep = i + 1;
		}
		cut.win_probability.resize(keep);
		cut.win_probability_plays.resize(keep);
	}
	return cut;
}

std::optional<int> RunReplayWatch::update(const std::string &event_id, const std::vector<Play> &plays)
{
	int newest = -1;
	for (const Play &play : plays) {
		if (replayable(play, ReplayFilter::Runs))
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
	const bool known = find_play(plays, newest_) != nullptr || newest_ < 0;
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
