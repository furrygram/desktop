/*
This file is part of a custom tdesktop modification.
It is kept outside the official Telegram source tree.
*/
#include "mod/streamermode/phonespoiler/mod_phone_spoiler.h"

#include "data/data_user.h"
#include "lang/lang_text_entity.h"
#include "main/main_session.h"
#include "main/main_session_settings.h"
#include "settings.h"
#include "ui/widgets/labels.h"

#include <QtCore/QDir>
#include <QtCore/QSettings>
#include <QtCore/QString>

#include <memory>

namespace Mod::PhoneSpoiler {
namespace {

[[nodiscard]] QString SettingsPath() {
	return cWorkingDir() + u"tdata/vibegram_phone_spoiler.ini"_q;
}

[[nodiscard]] Logic::Selection LoadSelection() {
	auto settings = QSettings(SettingsPath(), QSettings::IniFormat);
	return Logic::Selection{
		.myNumber = settings.value(u"my_number"_q, false).toBool(),
		.otherNumbers = settings.value(u"other_numbers"_q, false).toBool(),
		.sharedContacts = settings.value(u"shared_contacts"_q, false).toBool(),
	};
}

void SaveSelection(Logic::Selection selection) {
	QDir().mkpath(cWorkingDir() + u"tdata"_q);
	auto settings = QSettings(SettingsPath(), QSettings::IniFormat);
	settings.setValue(u"my_number"_q, selection.myNumber);
	settings.setValue(u"other_numbers"_q, selection.otherNumbers);
	settings.setValue(u"shared_contacts"_q, selection.sharedContacts);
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

[[nodiscard]] TextWithEntities SpoilPhoneDigits(TextWithEntities text) {
	if (text.text.isEmpty() || HasSpoiler(text)) {
		return text;
	}
	auto firstDigit = 0;
	while (firstDigit != text.text.size()
		&& !text.text[firstDigit].isDigit()) {
		++firstDigit;
	}
	if (firstDigit == text.text.size()) {
		return text;
	}
	text.entities.push_back({
		EntityType::Spoiler,
		firstDigit,
		int(text.text.size()) - firstDigit,
	});
	return text;
}

[[nodiscard]] bool IsHiddenFor(
		not_null<UserData*> user,
		Logic::Selection selection) {
	if (user->isBot() || user->isServiceUser()) {
		return false;
	}
	if (user->isSelf()) {
		return selection.myNumber
			|| user->session().settings().phoneNumberHidden();
	}
	return selection.otherNumbers;
}

[[nodiscard]] bool IsSelfCurrentlyHidden(not_null<UserData*> user) {
	return user->session().settings().phoneNumberHidden()
		|| CurrentSelection().myNumber;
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

rpl::producer<bool> SelfPhoneHiddenValue(not_null<UserData*> user) {
	return rpl::combine(
		user->session().settings().phoneNumberHiddenValue(),
		SelectionValue() | rpl::map([](const Logic::Selection &selection) {
			return selection.myNumber;
		})
	) | rpl::map([](bool official, bool mine) {
		return official || mine;
	}) | rpl::distinct_until_changed();
}

rpl::producer<TextWithEntities> DecorateMyPhoneValue(
		rpl::producer<TextWithEntities> phone) {
	return rpl::combine(
		std::move(phone),
		SelectionValue() | rpl::map([](const Logic::Selection &selection) {
			return selection.myNumber;
		})
	) | rpl::map([](TextWithEntities text, bool hidden) {
		return hidden ? SpoilPhoneDigits(std::move(text)) : std::move(text);
	});
}

TextWithEntities DecoratePhoneNow(
		not_null<UserData*> user,
		TextWithEntities text) {
	if (!IsHiddenFor(user, CurrentSelection())) {
		return text;
	}
	return SpoilPhoneDigits(std::move(text));
}

rpl::producer<TextWithEntities> DecoratePhoneValue(
		not_null<UserData*> user,
		rpl::producer<TextWithEntities> phone) {
	if (user->isBot() || user->isServiceUser()) {
		return phone;
	}
	if (user->isSelf()) {
		return rpl::combine(
			std::move(phone),
			SelfPhoneHiddenValue(user)
		) | rpl::map([](TextWithEntities text, bool hidden) {
			return hidden
				? SpoilPhoneDigits(std::move(text))
				: std::move(text);
		});
	}
	return rpl::combine(
		std::move(phone),
		SelectionValue() | rpl::map([](const Logic::Selection &selection) {
			return selection.otherNumbers;
		})
	) | rpl::map([](TextWithEntities text, bool hidden) {
		return hidden ? SpoilPhoneDigits(std::move(text)) : std::move(text);
	});
}

rpl::producer<TextWithEntities> DecorateSelectedPhoneValue(
		bool self,
		rpl::producer<QString> phone) {
	return rpl::combine(
		std::move(phone) | rpl::map([](const QString &text) {
			return tr::marked(text);
		}),
		SelectionValue() | rpl::map([self](const Logic::Selection &selection) {
			return self ? selection.myNumber : selection.otherNumbers;
		})
	) | rpl::map([](TextWithEntities text, bool hidden) {
		return hidden ? SpoilPhoneDigits(std::move(text)) : std::move(text);
	});
}

bool SharedContactPhonesHidden() {
	return CurrentSelection().sharedContacts;
}

TextWithEntities DecorateSharedContactPhone(TextWithEntities text) {
	return SharedContactPhonesHidden()
		? SpoilPhoneDigits(std::move(text))
		: text;
}

void DecoratePhoneTitle(
		not_null<Ui::FlatLabel*> label,
		not_null<UserData*> user,
		QString title,
		QString phone) {
	const auto apply = [=](bool hidden) {
		if (!hidden || phone.isEmpty()) {
			label->setText(title);
			return;
		}
		const auto position = title.indexOf(phone);
		if (position < 0) {
			label->setText(title);
			return;
		}
		auto firstDigit = 0;
		while (firstDigit != phone.size() && !phone[firstDigit].isDigit()) {
			++firstDigit;
		}
		if (firstDigit == phone.size()) {
			label->setText(title);
			return;
		}
		auto text = TextWithEntities{ title };
		text.entities.push_back({
			EntityType::Spoiler,
			int(position) + firstDigit,
			int(phone.size()) - firstDigit,
		});
		label->setMarkedText(text);
	};
	apply(IsSelfCurrentlyHidden(user));
	SelfPhoneHiddenValue(user) | rpl::on_next([=](bool hidden) {
		apply(hidden);
	}, label->lifetime());
}

} // namespace Mod::PhoneSpoiler
