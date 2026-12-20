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
	if (settings.contains(u"mode"_q)) {
		const auto value = settings.value(u"mode"_q).toInt();
		result.mode = (value == int(Logic::Mode::Telegram))
			? Logic::Mode::Telegram
			: (value == int(Logic::Mode::Bot))
			? Logic::Mode::Bot
			: Logic::Mode::Both;
	} else if (settings.contains(u"telegram_api"_q)
		|| settings.contains(u"bot_api"_q)) {
		const auto telegram = settings.value(u"telegram_api"_q, true).toBool();
		const auto bot = settings.value(u"bot_api"_q, true).toBool();
		result.mode = (telegram && !bot)
			? Logic::Mode::Telegram
			: (!telegram && bot)
			? Logic::Mode::Bot
			: Logic::Mode::Both;
	}
	return result;
}

void SaveState(Logic::State state) {
	QDir().mkpath(cWorkingDir() + u"tdata"_q);
	auto settings = QSettings(SettingsPath(), QSettings::IniFormat);
	settings.setValue(u"enabled"_q, state.enabled);
	settings.setValue(u"mode"_q, int(state.mode));
	settings.setValue(u"spoiler"_q, state.spoiler);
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
		if (!state.enabled) {
			return TextWithEntities();
		}
		auto result = TextWithEntities();
		const auto addLine = [&](const QString &label, Logic::ApiMode mode) {
			const auto formatted = Logic::FormatPeerId(type, bareId, mode);
			if (formatted.empty()) {
				return;
			}
			const auto id = QString::fromStdString(formatted);
			auto line = Ui::Text::Wrapped(
				Ui::Text::Link(
					label + u": "_q + id,
					u"internal:~peer_id~:copy:"_q + id),
				EntityType::Code);
			if (!result.text.isEmpty()) {
				result.text.append('\n');
			}
			result.append(std::move(line));
		};
		if (Logic::ShowsApi(state.mode, Logic::ApiMode::Telegram)) {
			addLine(u"Telegram API"_q, Logic::ApiMode::Telegram);
		}
		if (Logic::ShowsApi(state.mode, Logic::ApiMode::Bot)) {
			addLine(u"Bot API"_q, Logic::ApiMode::Bot);
		}
		if (state.spoiler && !result.text.isEmpty()) {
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
