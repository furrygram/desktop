/*
This file is part of a custom tdesktop modification.
It is kept outside the official Telegram source tree.
*/
#include "mod/lastseen/mod_lastseen.h"

#include "mod/lastseen/mod_lastseen_logic.h"
#include "mod/storage/mod_storage_qt.h"

#include "base/unixtime.h"
#include "core/application.h"
#include "data/data_changes.h"
#include "data/data_session.h"
#include "data/data_user.h"
#include "lang/lang_keys.h"
#include "main/main_account.h"
#include "main/main_domain.h"
#include "main/main_session.h"
#include "settings.h"

#include <QtCore/QDate>
#include <QtCore/QDateTime>
#include <QtCore/QDir>
#include <QtCore/QFile>
#include <QtCore/QFileInfo>
#include <QtCore/QLocale>
#include <QtCore/QString>

#include <algorithm>
#include <unordered_map>

namespace Mod::LastSeen {
namespace {

[[nodiscard]] std::unordered_map<const void*, Logic::Tracker> &Trackers() {
	static auto result = std::unordered_map<const void*, Logic::Tracker>();
	return result;
}

[[nodiscard]] Logic::Tracker &TrackerFor(not_null<UserData*> user) {
	return Trackers()[&user->session()];
}

[[nodiscard]] Logic::Tracker *FindTrackerForSession(const void *session) {
	auto &trackers = Trackers();
	const auto i = trackers.find(session);
	return (i != trackers.end()) ? &i->second : nullptr;
}

[[nodiscard]] Logic::Tracker *FindTracker(not_null<UserData*> user) {
	return FindTrackerForSession(&user->session());
}

constexpr auto kEnabledKey = "lastseen.enabled";

struct EnabledState {
	bool loaded = false;
	bool enabled = false;
};

[[nodiscard]] EnabledState &EnabledStateRef() {
	static auto state = EnabledState();
	return state;
}

void MigrateLegacyEnabled() {
	const auto path = cWorkingDir() + u"tdata/vibegram_lastseen_enabled"_q;
	if (!QFileInfo::exists(path)) {
		return;
	}
	if (!Mod::Storage::ConfigContains(kEnabledKey)) {
		auto file = QFile(path);
		if (file.open(QIODevice::ReadOnly)) {
			const auto enabled = (file.readAll().trimmed() == "1");
			file.close();
			if (!Mod::Storage::ConfigSet(kEnabledKey, enabled)) {
				return;
			}
		}
	}
	QFile::remove(path);
}

void EnsureEnabledLoaded() {
	auto &state = EnabledStateRef();
	if (state.loaded) {
		return;
	}
	state.loaded = true;
	MigrateLegacyEnabled();
	state.enabled = Mod::Storage::ConfigBool(kEnabledKey, false);
}

void RefreshDisplayedStatuses() {
	for (const auto &[index, account] : Core::App().domain().accounts()) {
		const auto session = account->maybeSession();
		if (!session) {
			continue;
		}
		const auto tracker = FindTrackerForSession(session);
		if (!tracker) {
			continue;
		}
		for (const auto id : tracker->ApproximateUsers()) {
			if (const auto user = session->data().userLoaded(UserId(id))) {
				session->changes().peerUpdated(
					user,
					Data::PeerUpdate::Flag::OnlineStatus);
			}
		}
	}
}

[[nodiscard]] bool ShouldTrack(not_null<UserData*> user) {
	return !user->isSelf() && !user->isBot() && !user->isServiceUser();
}

[[nodiscard]] Logic::Status ToLogic(
		Data::LastseenStatus status,
		TimeId now) {
	return Logic::Status{
		.online = status.isOnline(now),
		.hidden = status.isHidden(),
		.localOnline = status.isLocalOnlineValue(),
		.onlineTill = TimeId(status.onlineTill()),
	};
}

[[nodiscard]] bool IsHiddenOffline(
		Data::LastseenStatus status,
		TimeId now) {
	return !status.isOnline(now) && status.isHidden();
}

[[nodiscard]] QString PrefixTildeBefore(
		QString text,
		const QString &value) {
	if (value.isEmpty()) {
		return text;
	}
	const auto index = text.indexOf(value);
	if (index < 0) {
		return text;
	}
	text.insert(index, QChar('~'));
	return text;
}

[[nodiscard]] QString PrefixTildeBeforeNumber(QString text, int number) {
	return PrefixTildeBefore(std::move(text), QString::number(number));
}

[[nodiscard]] QString FormatApproximateHeader(
		TimeId observed,
		TimeId now) {
	const auto elapsed = std::max<TimeId>(0, now - observed);
	const auto minutes = elapsed / 60;
	if (!minutes) {
		return tr::lng_status_lastseen_now(tr::now);
	} else if (minutes < 60) {
		return PrefixTildeBeforeNumber(
			tr::lng_status_lastseen_minutes(tr::now, lt_count, minutes),
			minutes);
	}
	const auto hours = elapsed / 3600;
	if (hours < 12) {
		return PrefixTildeBeforeNumber(
			tr::lng_status_lastseen_hours(tr::now, lt_count, hours),
			hours);
	}
	const auto onlineFull = base::unixtime::parse(observed);
	const auto nowFull = base::unixtime::parse(now);
	const auto locale = QLocale();
	const auto onlineTime = locale.toString(
		onlineFull.time(),
		QLocale::ShortFormat);
	if (onlineFull.date() == nowFull.date()) {
		return PrefixTildeBefore(
			tr::lng_status_lastseen_today(tr::now, lt_time, onlineTime),
			onlineTime);
	} else if (onlineFull.date().addDays(1) == nowFull.date()) {
		return PrefixTildeBefore(
			tr::lng_status_lastseen_yesterday(tr::now, lt_time, onlineTime),
			onlineTime);
	}
	const auto date = locale.toString(onlineFull.date(), QLocale::ShortFormat);
	return PrefixTildeBefore(
		tr::lng_status_lastseen_date(tr::now, lt_date, date),
		date);
}

[[nodiscard]] QString FormatApproximateFull(TimeId observed, TimeId now) {
	const auto onlineFull = base::unixtime::parse(observed);
	const auto nowFull = base::unixtime::parse(now);
	const auto locale = QLocale();
	const auto onlineTime = locale.toString(
		onlineFull.time(),
		QLocale::ShortFormat);
	if (onlineFull.date() == nowFull.date()) {
		return PrefixTildeBefore(
			tr::lng_status_lastseen_today(tr::now, lt_time, onlineTime),
			onlineTime);
	} else if (onlineFull.date().addDays(1) == nowFull.date()) {
		return PrefixTildeBefore(
			tr::lng_status_lastseen_yesterday(tr::now, lt_time, onlineTime),
			onlineTime);
	}
	const auto date = locale.toString(onlineFull.date(), QLocale::ShortFormat);
	auto result = tr::lng_status_lastseen_date_time(
		tr::now,
		lt_date,
		date,
		lt_time,
		onlineTime);
	result = PrefixTildeBefore(std::move(result), date);
	return PrefixTildeBefore(std::move(result), onlineTime);
}

} // namespace

bool ApproximateLastSeenEnabled() {
	EnsureEnabledLoaded();
	return EnabledStateRef().enabled;
}

void SetApproximateLastSeenEnabled(bool enabled) {
	EnsureEnabledLoaded();
	auto &state = EnabledStateRef();
	if (state.enabled == enabled) {
		return;
	}
	state.enabled = enabled;
	Mod::Storage::ConfigSet(kEnabledKey, enabled);
	RefreshDisplayedStatuses();
}

void OnStatusUpdated(
		not_null<UserData*> user,
		Data::LastseenStatus was,
		Data::LastseenStatus now) {
	if (!ShouldTrack(user)) {
		return;
	}
	const auto time = base::unixtime::now();
	TrackerFor(user).ObserveStatus(
		user->id.value,
		ToLogic(was, time),
		ToLogic(now, time),
		time);
}

std::optional<QString> OnlineText(not_null<UserData*> user, TimeId now) {
	if (!ShouldTrack(user) || !ApproximateLastSeenEnabled()) {
		return std::nullopt;
	}
	if (!now) {
		now = base::unixtime::now();
	}
	const auto status = user->lastseen();
	if (!IsHiddenOffline(status, now)) {
		return std::nullopt;
	}
	const auto tracker = FindTracker(user);
	if (!tracker) {
		return std::nullopt;
	}
	const auto observed = tracker->ApproximateLastSeen(
		user->id.value,
		ToLogic(status, now),
		now);
	if (!observed) {
		return std::nullopt;
	}
	return FormatApproximateHeader(*observed, now);
}

std::optional<QString> OnlineTextFull(
		not_null<UserData*> user,
		TimeId now) {
	if (!ShouldTrack(user) || !ApproximateLastSeenEnabled()) {
		return std::nullopt;
	}
	if (!now) {
		now = base::unixtime::now();
	}
	const auto status = user->lastseen();
	if (!IsHiddenOffline(status, now)) {
		return std::nullopt;
	}
	const auto tracker = FindTracker(user);
	if (!tracker) {
		return std::nullopt;
	}
	const auto observed = tracker->ApproximateLastSeen(
		user->id.value,
		ToLogic(status, now),
		now);
	if (!observed) {
		return std::nullopt;
	}
	return FormatApproximateFull(*observed, now);
}

std::optional<crl::time> OnlineChangeTimeout(
		not_null<UserData*> user,
		TimeId now) {
	if (!ShouldTrack(user) || !ApproximateLastSeenEnabled()) {
		return std::nullopt;
	}
	if (!now) {
		now = base::unixtime::now();
	}
	const auto status = user->lastseen();
	if (!IsHiddenOffline(status, now)) {
		return std::nullopt;
	}
	const auto tracker = FindTracker(user);
	if (!tracker) {
		return std::nullopt;
	}
	const auto observed = tracker->ApproximateLastSeen(
		user->id.value,
		ToLogic(status, now),
		now);
	if (!observed) {
		return std::nullopt;
	}
	auto seconds = Logic::ApproximateChangeInSeconds(*observed, now);
	if (!seconds) {
		const auto nowFull = base::unixtime::parse(now);
		const auto tomorrow = nowFull.date().addDays(1).startOfDay();
		const auto untilMidnight = nowFull.secsTo(tomorrow);
		seconds = int(std::clamp<qint64>(untilMidnight, 1, 86400));
	}
	const auto timeout = crl::time(*seconds) * 1000;
	return std::clamp<crl::time>(timeout, 1000, 86400 * crl::time(1000));
}

} // namespace Mod::LastSeen
