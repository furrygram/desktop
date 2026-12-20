/*
This file is part of a custom tdesktop modification.
It is kept outside the official Telegram source tree.
*/
#include "mod/profileid/mod_profile_id.h"

#include "data/data_peer.h"
#include "data/data_peer_id.h"
#include "lang/lang_instance.h"
#include "settings.h"
#include "ui/text/text_utilities.h"

#include <QtCore/QDir>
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
	result.enabled = settings.value(u"enabled"_q, false).toBool();
	const auto hasTelegram = settings.contains(u"telegram_api"_q);
	const auto hasBot = settings.contains(u"bot_api"_q);
	if (hasTelegram || hasBot) {
		result.showTelegram = settings.value(u"telegram_api"_q, true).toBool();
		result.showBot = settings.value(u"bot_api"_q, true).toBool();
	} else if (settings.contains(u"mode"_q)) {
		const auto oldMode = settings.value(u"mode"_q).toInt();
		result.showTelegram = (oldMode == int(Logic::ApiMode::Telegram));
		result.showBot = !result.showTelegram;
	}
	return result;
}

void SaveState(Logic::State state) {
	QDir().mkpath(cWorkingDir() + u"tdata"_q);
	auto settings = QSettings(SettingsPath(), QSettings::IniFormat);
	settings.setValue(u"enabled"_q, state.enabled);
	settings.setValue(u"telegram_api"_q, state.showTelegram);
	settings.setValue(u"bot_api"_q, state.showBot);
	settings.remove(u"mode"_q);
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

rpl::producer<TextWithEntities> ValueForPeer(
		not_null<PeerData*> peer,
		Logic::ApiMode mode) {
	const auto type = PeerTypeFor(peer);
	const auto bareId = peer->id.value & PeerId::kChatTypeMask;
	return StateValue() | rpl::map([=](const Logic::State &state) {
		const auto value = Logic::DisplayPeerId(state, type, bareId, mode);
		if (value.empty()) {
			return TextWithEntities();
		}
		const auto text = QString::fromStdString(value);
		auto result = Ui::Text::Wrapped(
			Ui::Text::Link(text, u"internal:~peer_id~:copy:"_q + text),
			EntityType::Code);
		return result;
	});
}

QString CopyIdText() {
	const auto language = Logic::ResolveLanguage(
		Lang::GetInstance().id().toStdString());
	return (language == Logic::Language::Russian)
		? u"Копировать ID"_q
		: u"Copy ID"_q;
}

QString SettingsControlId() {
	return u"vibegram/show_profile_id"_q;
}

bool LegacyBelowAboutEnabled() {
	return false;
}

} // namespace Mod::ProfileId
