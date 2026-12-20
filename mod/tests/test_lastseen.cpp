/*
This file is part of a custom tdesktop modification.
It is kept outside the official Telegram source tree.
*/
#include "mod/lastseen/mod_lastseen_logic.h"

#include <cstdio>
#include <cstdlib>

namespace {

using namespace Mod::LastSeen::Logic;

[[nodiscard]] Status Online(Time till, bool local = false) {
	return Status{
		.online = true,
		.hidden = local,
		.localOnline = local,
		.onlineTill = till,
	};
}

[[nodiscard]] Status HiddenOffline() {
	return Status{
		.online = false,
		.hidden = true,
		.localOnline = false,
		.onlineTill = 0,
	};
}

[[nodiscard]] Status ExactOffline(Time till) {
	return Status{
		.online = false,
		.hidden = false,
		.localOnline = false,
		.onlineTill = till,
	};
}

void Check(bool condition, const char *message) {
	if (!condition) {
		std::fprintf(stderr, "lastseen test failed: %s\n", message);
		std::exit(1);
	}
}

void TestServerOnlineThenHiddenOffline() {
	auto tracker = Tracker();
	const auto was = Status();
	const auto online = Online(1000);
	tracker.ObserveStatus(42, was, online, 900);
	tracker.ObserveStatus(42, online, HiddenOffline(), 960);
	const auto result = tracker.ApproximateLastSeen(42, HiddenOffline(), 960);
	Check(result.has_value(), "online->hidden must record approximate time");
	Check(*result == 960, "approximate time must equal the offline observation");
}

void TestHiddenStatusChangesKeepRecordedTime() {
	auto tracker = Tracker();
	const auto online = Online(1000);
	const auto hidden = HiddenOffline();
	tracker.ObserveStatus(42, Status(), online, 900);
	tracker.ObserveStatus(42, online, hidden, 960);
	tracker.ObserveStatus(42, hidden, hidden, 1200);
	const auto result = tracker.ApproximateLastSeen(42, hidden, 1500);
	Check(result.has_value(), "hidden status must keep recorded time");
	Check(*result == 960, "hidden status must not overwrite recorded time");
}

void TestExactOfflineClearsApproximate() {
	auto tracker = Tracker();
	const auto online = Online(1000);
	const auto hidden = HiddenOffline();
	const auto exact = ExactOffline(980);
	tracker.ObserveStatus(42, Status(), online, 900);
	tracker.ObserveStatus(42, online, hidden, 960);
	tracker.ObserveStatus(42, hidden, exact, 1000);
	Check(!tracker.ApproximateLastSeen(42, exact, 1000), "exact offline must clear approximate");
}

void TestLocalPseudoOnlineExpiryUsesActivityTime() {
	auto tracker = Tracker();
	const auto localOnline = Online(1030, true);
	tracker.ObserveStatus(7, Status(), localOnline, 1000);
	const auto expired = Status{
		.online = false,
		.hidden = true,
		.localOnline = true,
		.onlineTill = 1030,
	};
	const auto result = tracker.ApproximateLastSeen(7, expired, 1060);
	Check(result.has_value(), "local pseudo-online expiry must record time");
	Check(*result == 1000, "local pseudo-online must use last activity time");
}

void TestLocalPseudoOnlineActivityRefresh() {
	auto tracker = Tracker();
	const auto first = Online(1030, true);
	const auto second = Online(1060, true);
	tracker.ObserveStatus(7, Status(), first, 1000);
	tracker.ObserveStatus(7, first, second, 1030);
	const auto expired = Status{
		.online = false,
		.hidden = true,
		.localOnline = true,
		.onlineTill = 1060,
	};
	const auto result = tracker.ApproximateLastSeen(7, expired, 1070);
	Check(result.has_value() && *result == 1030, "refresh must update last activity time");
}

void TestNewOnlineCycleReplacesOldRecord() {
	auto tracker = Tracker();
	const auto online = Online(1000);
	const auto hidden = HiddenOffline();
	tracker.ObserveStatus(42, Status(), online, 900);
	tracker.ObserveStatus(42, online, hidden, 960);
	const auto secondOnline = Online(2500);
	tracker.ObserveStatus(42, hidden, secondOnline, 2400);
	Check(!tracker.ApproximateLastSeen(42, secondOnline, 2400), "online must not show approximation");
	tracker.ObserveStatus(42, secondOnline, hidden, 2460);
	const auto result = tracker.ApproximateLastSeen(42, hidden, 2460);
	Check(result.has_value() && *result == 2460, "new cycle must replace old record");
}

void TestOnlineStatusDoesNotUseApproximation() {
	auto tracker = Tracker();
	const auto online = Online(1000);
	tracker.ObserveStatus(42, Status(), online, 900);
	Check(!tracker.ApproximateLastSeen(42, online, 950), "online must stay online");
}

void TestUnknownHiddenUserHasNoApproximation() {
	auto tracker = Tracker();
	Check(!tracker.ApproximateLastSeen(99, HiddenOffline(), 1000), "unknown hidden user falls back to official text");
}

void TestApproximateUsersList() {
	auto tracker = Tracker();
	const auto online = Online(1000);
	const auto hidden = HiddenOffline();
	tracker.ObserveStatus(42, Status(), online, 900);
	tracker.ObserveStatus(42, online, hidden, 960);
	tracker.ObserveStatus(43, Status(), online, 900);
	const auto listed = tracker.ApproximateUsers();
	Check(listed.size() == 1 && listed[0] == 42,
		"only users with recorded hidden offline time are listed");
	tracker.ObserveStatus(42, hidden, ExactOffline(980), 1000);
	Check(tracker.ApproximateUsers().empty(),
		"exact offline status removes user from approximation list");
}

void TestChangeTimeout() {
	const auto at57Minutes = ApproximateChangeInSeconds(1000, 1000 + 57 * 60);
	Check(at57Minutes.has_value() && *at57Minutes == 60, "57 minutes -> next minute tick");
	const auto midMinute = ApproximateChangeInSeconds(1000, 1000 + 57 * 60 + 5);
	Check(midMinute.has_value() && *midMinute == 55, "mid-minute -> remaining seconds");
	const auto oneHour = ApproximateChangeInSeconds(1000, 1000 + 3600);
	Check(oneHour.has_value() && *oneHour == 3600, "one hour -> next hour tick");
	const auto almostTwelve = ApproximateChangeInSeconds(1000, 1000 + 12 * 3600 - 1);
	Check(almostTwelve.has_value() && *almostTwelve == 1, "12h boundary -> one second");
	Check(!ApproximateChangeInSeconds(1000, 1000 + 12 * 3600), "12h+ delegates to midnight");
}

} // namespace

int main() {
	TestServerOnlineThenHiddenOffline();
	TestHiddenStatusChangesKeepRecordedTime();
	TestExactOfflineClearsApproximate();
	TestLocalPseudoOnlineExpiryUsesActivityTime();
	TestLocalPseudoOnlineActivityRefresh();
	TestNewOnlineCycleReplacesOldRecord();
	TestOnlineStatusDoesNotUseApproximation();
	TestUnknownHiddenUserHasNoApproximation();
	TestApproximateUsersList();
	TestChangeTimeout();
	std::puts("mod_lastseen: all checks passed");
	return 0;
}
