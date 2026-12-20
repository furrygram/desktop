/*
This file is part of a custom tdesktop modification.
It is kept outside the official Telegram source tree.
*/
#include "mod/streamermode/usernamespoiler/mod_username_spoiler.h"

#include "data/data_peer.h"
#include "settings.h"
#include "ui/text/text_extended_data.h"
#include "ui/widgets/labels.h"

#include <QtCore/QDir>
#include <QtCore/QSettings>
#include <QtCore/QString>

#include <memory>

namespace Mod::UsernameSpoiler {
namespace {

[[nodiscard]] QString SettingsPath() {
	return cWorkingDir() + u"tdata/vibegram_username_spoiler.ini"_q;
}

[[nodiscard]] Logic::Selection LoadSelection() {
	auto settings = QSettings(SettingsPath(), QSettings::IniFormat);
	return Logic::Selection{
		.myUsername = settings.value(u"my_username"_q, false).toBool(),
		.otherUsernames = settings.value(
			u"other_usernames"_q,
			false).toBool(),
	};
}

void SaveSelection(Logic::Selection selection) {
	QDir().mkpath(cWorkingDir() + u"tdata"_q);
	auto settings = QSettings(SettingsPath(), QSettings::IniFormat);
	settings.setValue(u"my_username"_q, selection.myUsername);
	settings.setValue(u"other_usernames"_q, selection.otherUsernames);
	settings.sync();
}

[[nodiscard]] rpl::variable<Logic::Selection> &SelectionVariable() {
	static auto result = std::make_unique<rpl::variable<Logic::Selection>>(
		LoadSelection());
	return *result;
}

[[nodiscard]] bool HasSpoiler(const TextWithEntities &text) {
	for (const auto &entity : text.entities) {
		if (entity.type() == EntityType::Spoiler) {
			return true;
		}
	}
	return false;
}

[[nodiscard]] TextWithEntities SpoilUsername(TextWithEntities text) {
	if (text.text.isEmpty() || HasSpoiler(text)) {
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
		if (!hidden || text.text.isEmpty() || HasSpoiler(text)) {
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
