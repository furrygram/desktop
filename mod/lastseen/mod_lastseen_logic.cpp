/*
This file is part of a custom tdesktop modification.
It is kept outside the official Telegram source tree.
*/
#include "mod/lastseen/mod_lastseen_logic.h"

#include <algorithm>

namespace Mod::LastSeen::Logic {

void Tracker::ObserveStatus(
		std::uint64_t user,
		const Status &was,
		const Status &now,
		Time nowTime) {
	if (now.online) {
		auto &entry = _entries[user];
		entry.pendingOnline = true;
		entry.localOnline = now.localOnline;
		entry.onlineSince = nowTime;
		entry.onlineTill = now.onlineTill;
		entry.approximateLastSeen = 0;
		return;
	}
	const auto i = _entries.find(user);
	if (i == _entries.end()) {
		return;
	}
	auto &entry = i->second;
	if (entry.pendingOnline || was.online) {
		if (now.hidden) {
			entry.approximateLastSeen = (nowTime > 0) ? nowTime : 1;
		}
		entry.pendingOnline = false;
		entry.localOnline = false;
		entry.onlineTill = 0;
	}
	if (!now.hidden) {
		_entries.erase(i);
	}
}

std::optional<Time> Tracker::ApproximateLastSeen(
		std::uint64_t user,
		const Status &current,
		Time nowTime) {
	const auto i = _entries.find(user);
	if (i == _entries.end()) {
		return std::nullopt;
	}
	auto &entry = i->second;
	if (current.online) {
		return std::nullopt;
	}
	if (entry.pendingOnline) {
		if (current.hidden) {
			if (entry.localOnline) {
				// Local pseudo-online keeps the time of the last activity.
				entry.approximateLastSeen = entry.onlineSince;
			} else {
				const auto till = entry.onlineTill;
				entry.approximateLastSeen = std::max<Time>(
					1,
					std::min(nowTime, till > 0 ? till : nowTime));
			}
		} else {
			entry.approximateLastSeen = 0;
		}
		entry.pendingOnline = false;
		entry.localOnline = false;
		entry.onlineTill = 0;
	}
	if (!current.hidden || entry.approximateLastSeen <= 0) {
		return std::nullopt;
	}
	return entry.approximateLastSeen;
}

std::vector<std::uint64_t> Tracker::ApproximateUsers() const {
	auto result = std::vector<std::uint64_t>();
	result.reserve(_entries.size());
	for (const auto &[user, entry] : _entries) {
		if (!entry.pendingOnline && entry.approximateLastSeen > 0) {
			result.push_back(user);
		}
	}
	return result;
}

void Tracker::Clear(std::uint64_t user) {
	_entries.erase(user);
}

void Tracker::Reset() {
	_entries.clear();
}

std::optional<int> ApproximateChangeInSeconds(
		Time approximateLastSeen,
		Time now) {
	if (approximateLastSeen <= 0 || now <= 0) {
		return std::nullopt;
	}
	const auto elapsed = std::max<Time>(0, now - approximateLastSeen);
	const auto minutes = elapsed / 60;
	if (minutes < 60) {
		return int((minutes + 1) * 60 - elapsed);
	}
	const auto hours = elapsed / 3600;
	if (hours < 12) {
		return int((hours + 1) * 3600 - elapsed);
	}
	return std::nullopt;
}

} // namespace Mod::LastSeen::Logic
