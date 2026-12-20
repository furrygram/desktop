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
#include "settings.h"
#include "ui/text/text_utilities.h"

#include <QtCore/QDate>
#include <QtCore/QDir>
#include <QtCore/QLocale>
#include <QtCore/QSettings>
#include <QtCore/QString>

#include <memory>

namespace Mod::ProfileId {
namespace {

[[nodiscard]] QString SettingsPath() {
	return cWorkingDir() + u"tdata/vibegram_profile_id.ini"_q;
}

[[nodiscard]] Logic::State LoadState() {
	auto settings = QSettings(SettingsPath(), QSettings::IniFormat);
	auto result = Logic::State();
	if (settings.contains(u"display_mode"_q)) {
		const auto mode = settings.value(u"display_mode"_q, 0).toInt();
		if (mode >= int(Logic::Mode::Hidden)
			&& mode <= int(Logic::Mode::BotApi)) {
			result.mode = static_cast<Logic::Mode>(mode);
		}
	} else if (settings.value(u"enabled"_q, false).toBool()) {
		result.mode = Logic::Mode::Telegram;
	}
	result.spoiler = settings.value(u"spoiler"_q, false).toBool();
	return result;
}

void SaveState(Logic::State state) {
	QDir().mkpath(cWorkingDir() + u"tdata"_q);
	auto settings = QSettings(SettingsPath(), QSettings::IniFormat);
	settings.setValue(u"display_mode"_q, int(state.mode));
	settings.setValue(u"spoiler"_q, state.spoiler);
	settings.remove(u"enabled"_q);
	settings.remove(u"mode"_q);
	settings.remove(u"telegram_api"_q);
	settings.remove(u"bot_api"_q);
	settings.sync();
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
