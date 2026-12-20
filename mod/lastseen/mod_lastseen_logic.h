/*
This file is part of a custom tdesktop modification.
It is kept outside the official Telegram source tree.
*/
#pragma once

#include <cstdint>
#include <optional>
#include <unordered_map>
#include <vector>

namespace Mod::LastSeen::Logic {

using Time = std::int32_t;

struct Status {
	bool online = false;
	bool hidden = false;
	bool localOnline = false;
	Time onlineTill = 0;
};

class Tracker final {
public:
	void ObserveStatus(
		std::uint64_t user,
		const Status &was,
		const Status &now,
		Time nowTime);

	[[nodiscard]] std::optional<Time> ApproximateLastSeen(
		std::uint64_t user,
		const Status &current,
		Time nowTime);

	[[nodiscard]] std::vector<std::uint64_t> ApproximateUsers() const;

	void Clear(std::uint64_t user);
	void Reset();

private:
	struct Entry {
		bool pendingOnline = false;
		bool localOnline = false;
		Time onlineSince = 0;
		Time onlineTill = 0;
		Time approximateLastSeen = 0;
	};

	std::unordered_map<std::uint64_t, Entry> _entries;
};

[[nodiscard]] std::optional<int> ApproximateChangeInSeconds(
	Time approximateLastSeen,
	Time now);

} // namespace Mod::LastSeen::Logic
