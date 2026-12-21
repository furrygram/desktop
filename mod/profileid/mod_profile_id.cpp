/*
This file is part of a custom tdesktop modification.
It is kept outside the official Telegram source tree.
*/
#include "mod/profileid/mod_profile_id.h"

#include "base/unixtime.h"
#include "data/data_channel.h"
#include "data/data_chat.h"
#include "data/data_peer.h"
#include "data/data_peer_id.h"
#include "mod/localization/mod_localization.h"
#include "mod/storage/mod_storage_qt.h"
#include "settings.h"
#include "ui/text/text_utilities.h"

#include <QtCore/QDate>
#include <QtCore/QDir>
#include <QtCore/QFile>
#include <QtCore/QFileInfo>
#include <QtCore/QLocale>
#include <QtCore/QSettings>
#include <QtCore/QString>

#include <memory>

namespace Mod::ProfileId {
namespace {

constexpr auto kModeKey = "profileid.display_mode";
constexpr auto kSpoilerKey = "profileid.spoiler";

[[nodiscard]] QString LegacySettingsPath() {
	return cWorkingDir() + u"tdata/vibegram_profile_id.ini"_q;
}

void MigrateLegacySettings() {
	const auto path = LegacySettingsPath();
	if (!QFileInfo::exists(path)) {
		return;
	}
	auto settings = QSettings(path, QSettings::IniFormat);
	auto ok = true;
	if (!Mod::Storage::ConfigContains(kModeKey)) {
		auto mode = Logic::Mode::Hidden;
		if (settings.contains(u"display_mode"_q)) {
			const auto raw = settings.value(u"display_mode"_q, 0).toInt();
			if (raw >= int(Logic::Mode::Hidden)
				&& raw <= int(Logic::Mode::BotApi)) {
				mode = static_cast<Logic::Mode>(raw);
			}
		} else if (settings.value(u"enabled"_q, false).toBool()) {
			mode = Logic::Mode::Telegram;
		}
		ok = Mod::Storage::ConfigSet(kModeKey, qint64(mode)) && ok;
	}
	if (!Mod::Storage::ConfigContains(kSpoilerKey)) {
		ok = Mod::Storage::ConfigSet(
			kSpoilerKey,
			settings.value(u"spoiler"_q, false).toBool()) && ok;
	}
	if (ok) {
		QFile::remove(path);
	}
}

[[nodiscard]] Logic::State LoadState() {
	MigrateLegacySettings();
	auto result = Logic::State();
	const auto mode = Mod::Storage::ConfigInt(kModeKey, 0);
	if (mode >= qint64(Logic::Mode::Hidden)
		&& mode <= qint64(Logic::Mode::BotApi)) {
		result.mode = static_cast<Logic::Mode>(mode);
	}
	result.spoiler = Mod::Storage::ConfigBool(kSpoilerKey, false);
	return result;
}

void SaveState(Logic::State state) {
	Mod::Storage::ConfigSet(kModeKey, qint64(state.mode));
	Mod::Storage::ConfigSet(kSpoilerKey, state.spoiler);
}

[[nodiscard]] rpl::variable<Logic::State> &StateVariable() {
	static auto result = std::make_unique<rpl::variable<Logic::State>>(
		LoadState());
	return *result;
}

[[nodiscard]] Logic::PeerType PeerTypeFor(not_null<PeerData*> peer) {
	if (peer->isChannel()) {
		return Logic::PeerType::Channel;
	} else if (peer->isChat()) {
		return Logic::PeerType::Chat;
	}
	return Logic::PeerType::User;
}

} // namespace

Logic::State CurrentState() {
	return StateVariable().current();
}

rpl::producer<Logic::State> StateValue() {
	return StateVariable().value();
}

void SetState(Logic::State state) {
	auto &variable = StateVariable();
	if (variable.current() == state) {
		return;
	}
	variable = state;
	SaveState(state);
}

rpl::producer<TextWithEntities> ValueForPeer(not_null<PeerData*> peer) {
	const auto type = PeerTypeFor(peer);
	const auto bareId = peer->id.value & PeerId::kChatTypeMask;
	return StateValue() | rpl::map([=](const Logic::State &state) {
		const auto formatted = Logic::DisplayPeerId(state, type, bareId);
		if (formatted.empty()) {
			return TextWithEntities();
		}
		const auto id = QString::fromStdString(formatted);
		auto result = Ui::Text::Wrapped(
			Ui::Text::Link(
				id,
				u"internal:~peer_id~:copy:"_q + id),
			EntityType::Code);
		if (state.spoiler) {
			result.entities.push_back({
				EntityType::Spoiler,
				0,
				int(result.text.size()),
			});
		}
		return result;
	});
}

QString CopyIdText() {
	return Localization::Tr(Localization::String::CopyId);
}

QString JoinDateLabel() {
	return Localization::Tr(Localization::String::JoinDateButton);
}

TextWithEntities JoinDateText(not_null<PeerData*> peer) {
	auto joined = false;
	auto broadcast = false;
	auto date = TimeId(0);
	if (const auto channel = peer->asChannel()) {
		broadcast = channel->isBroadcast();
		if (!channel->amCreator() && channel->inviteDate > 0) {
			joined = true;
			date = channel->inviteDate;
		} else {
			date = channel->date;
		}
	} else if (const auto chat = peer->asChat()) {
		date = chat->date;
	} else {
		return {};
	}
	if (date <= 0) {
		return {};
	}
	const auto russian = Localization::Russian();
	const auto locale = russian
		? QLocale(QLocale::Russian, QLocale::Russia)
		: QLocale(QLocale::English, QLocale::UnitedStates);
	const auto formattedDate = locale.toString(
		base::unixtime::parse(date).date(),
		QLocale::LongFormat);
	const auto pattern = Localization::Tr(joined
		? (broadcast
			? Localization::String::JoinDateChannel
			: Localization::String::JoinDateGroup)
		: Localization::String::JoinDateCreated);
	return TextWithEntities::Simple(pattern.arg(peer->name(), formattedDate));
}

QString SettingsControlId() {
	return u"vibegram/show_profile_id"_q;
}

bool LegacyBelowAboutEnabled() {
	return false;
}

} // namespace Mod::ProfileId
