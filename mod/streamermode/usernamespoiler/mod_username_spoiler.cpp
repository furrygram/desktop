/*
This file is part of a custom tdesktop modification.
It is kept outside the official Telegram source tree.
*/
#include "mod/streamermode/masking_utils.h"
#include "mod/streamermode/usernamespoiler/mod_username_spoiler.h"
#include "mod/storage/mod_storage_qt.h"

#include "data/data_peer.h"
#include "settings.h"
#include "ui/text/text_extended_data.h"
#include "ui/widgets/labels.h"

#include <QtCore/QDir>
#include <QtCore/QFile>
#include <QtCore/QFileInfo>
#include <QtCore/QSettings>
#include <QtCore/QString>

#include <memory>

namespace Mod::UsernameSpoiler {
namespace {

constexpr auto kMyUsernameKey = "username_spoiler.my_username";
constexpr auto kOtherUsernamesKey = "username_spoiler.other_usernames";

void MigrateLegacySettings() {
	const auto path = cWorkingDir()
		+ u"tdata/vibegram_username_spoiler.ini"_q;
	if (!QFileInfo::exists(path)) {
		return;
	}
	auto settings = QSettings(path, QSettings::IniFormat);
	auto ok = true;
	if (!Mod::Storage::ConfigContains(kMyUsernameKey)) {
		ok = Mod::Storage::ConfigSet(
			kMyUsernameKey,
			settings.value(u"my_username"_q, false).toBool()) && ok;
	}
	if (!Mod::Storage::ConfigContains(kOtherUsernamesKey)) {
		ok = Mod::Storage::ConfigSet(
			kOtherUsernamesKey,
			settings.value(
				u"other_usernames"_q,
				false).toBool()) && ok;
	}
	if (ok) {
		QFile::remove(path);
	}
}

[[nodiscard]] Logic::Selection LoadSelection() {
	MigrateLegacySettings();
	return Logic::Selection{
		.myUsername = Mod::Storage::ConfigBool(kMyUsernameKey, false),
		.otherUsernames = Mod::Storage::ConfigBool(
			kOtherUsernamesKey,
			false),
	};
}

void SaveSelection(Logic::Selection selection) {
	Mod::Storage::ConfigSet(kMyUsernameKey, selection.myUsername);
	Mod::Storage::ConfigSet(kOtherUsernamesKey, selection.otherUsernames);
}

[[nodiscard]] rpl::variable<Logic::Selection> &SelectionVariable() {
	static auto result = std::make_unique<rpl::variable<Logic::Selection>>(
		LoadSelection());
	return *result;
}

[[nodiscard]] TextWithEntities SpoilUsername(TextWithEntities text) {
	if (text.text.isEmpty()
		|| StreamerMode::MaskingUtils::HasSpoiler(text)) {
		return text;
	}
	auto start = 0;
	while (start != text.text.size() && text.text[start] == QChar('@')) {
		++start;
	}
	if (start == 0) {
		if (text.text.indexOf(QChar('@')) < 0) {
			return text;
		}
	}
	if (start == text.text.size()) {
		return text;
	}
	text.entities.push_back({
		EntityType::Spoiler,
		start,
		int(text.text.size()) - start,
	});
	return text;
}

} // namespace

Logic::Selection CurrentSelection() {
	return SelectionVariable().current();
}

rpl::producer<Logic::Selection> SelectionValue() {
	return SelectionVariable().value();
}

void SetSelection(Logic::Selection selection) {
	auto &variable = SelectionVariable();
	if (variable.current() == selection) {
		return;
	}
	variable = selection;
	SaveSelection(selection);
}

rpl::producer<TextWithEntities> DecorateUsernameValue(
		not_null<PeerData*> peer,
		rpl::producer<TextWithEntities> username) {
	const auto self = peer->isSelf();
	return rpl::combine(
		std::move(username),
		SelectionValue() | rpl::map([self](const Logic::Selection &selection) {
			return self
				? selection.myUsername
				: selection.otherUsernames;
		})
	) | rpl::map([](TextWithEntities text, bool hidden) {
		return hidden ? SpoilUsername(std::move(text)) : std::move(text);
	});
}

TextWithEntities DecorateSelectedUsernameNow(
		bool self,
		TextWithEntities username) {
	const auto hidden = self
		? CurrentSelection().myUsername
		: CurrentSelection().otherUsernames;
	return hidden ? SpoilUsername(std::move(username)) : std::move(username);
}

rpl::producer<TextWithEntities> DecorateSelectedUsernameValue(
		bool self,
		rpl::producer<TextWithEntities> username) {
	return rpl::combine(
		std::move(username),
		SelectionValue() | rpl::map([self](const Logic::Selection &selection) {
			return self
				? selection.myUsername
				: selection.otherUsernames;
		})
	) | rpl::map([](TextWithEntities text, bool hidden) {
		return hidden ? SpoilUsername(std::move(text)) : std::move(text);
	});
}

rpl::producer<TextWithEntities> DecorateUsernamesSubtextValue(
		not_null<PeerData*> peer,
		rpl::producer<TextWithEntities> subtext) {
	const auto self = peer->isSelf();
	return rpl::combine(
		std::move(subtext),
		SelectionValue() | rpl::map([self](const Logic::Selection &selection) {
			return self
				? selection.myUsername
				: selection.otherUsernames;
		})
	) | rpl::map([](TextWithEntities text, bool hidden) {
		if (!hidden
			|| text.text.isEmpty()
			|| StreamerMode::MaskingUtils::HasSpoiler(text)) {
			return text;
		}
		const auto at = text.text.indexOf(QChar('@'));
		if (at < 0) {
			return text;
		}
		text.entities.push_back({
			EntityType::Spoiler,
			int(at),
			int(text.text.size() - at),
		});
		return text;
	});
}

void OverrideLinkClickHandlerPreservingSpoilers(
		not_null<Ui::FlatLabel*> label,
		Fn<void(QString)> handler) {
	label->setClickHandlerFilter([handler = std::move(handler)](
			const ClickHandlerPtr &link,
			Qt::MouseButton button) {
		if (button != Qt::LeftButton) {
			return true;
		}
		if (dynamic_cast<Ui::Text::SpoilerClickHandler*>(link.get())) {
			return true;
		}
		handler(link->url());
		return false;
	});
}

} // namespace Mod::UsernameSpoiler
