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
	result.spoiler = settings.value(u"spoiler"_q, false).toBool();
	return result;
}

void SaveState(Logic::State state) {
	QDir().mkpath(cWorkingDir() + u"tdata"_q);
	auto settings = QSettings(SettingsPath(), QSettings::IniFormat);
	settings.setValue(u"enabled"_q, state.enabled);
	settings.setValue(u"spoiler"_q, state.spoiler);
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

[[nodiscard]] bool Russian() {
	return Logic::ResolveLanguage(
		Lang::GetInstance().id().toStdString()) == Logic::Language::Russian;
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
		const auto formatted = Logic::DisplayPeerId(
			state,
			type,
			bareId,
			Logic::ApiMode::Telegram);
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

QString BotApiIdForPeer(not_null<PeerData*> peer) {
	const auto type = PeerTypeFor(peer);
	const auto bareId = peer->id.value & PeerId::kChatTypeMask;
	return QString::fromStdString(
		Logic::FormatPeerId(type, bareId, Logic::ApiMode::Bot));
}

QString CopyIdText() {
	return Russian() ? u"Копировать ID"_q : u"Copy ID"_q;
}

QString BotCopyLabel() {
	return Russian()
		? u"Копировать Bot API ID"_q
		: u"Copy Bot API ID"_q;
}

QString BotCopiedToast() {
	return Russian()
		? u"Bot API ID скопирован в буфер обмена."_q
		: u"Bot API ID copied to clipboard."_q;
}

QString SettingsControlId() {
	return u"vibegram/show_profile_id"_q;
}

bool LegacyBelowAboutEnabled() {
	return false;
}

} // namespace Mod::ProfileId
