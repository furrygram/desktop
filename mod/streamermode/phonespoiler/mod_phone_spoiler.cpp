/*
This file is part of a custom tdesktop modification.
It is kept outside the official Telegram source tree.
*/
#include "mod/streamermode/masking_utils.h"
#include "mod/streamermode/phonespoiler/mod_phone_spoiler.h"
#include "mod/storage/mod_storage_qt.h"

#include "data/data_user.h"
#include "lang/lang_text_entity.h"
#include "main/main_session.h"
#include "main/main_session_settings.h"
#include "settings.h"
#include "ui/widgets/labels.h"

#include <QtCore/QDir>
#include <QtCore/QFile>
#include <QtCore/QFileInfo>
#include <QtCore/QSettings>
#include <QtCore/QString>

#include <memory>

namespace Mod::PhoneSpoiler {
namespace {

constexpr auto kMyNumberKey = "phone_spoiler.my_number";
constexpr auto kOtherNumbersKey = "phone_spoiler.other_numbers";
constexpr auto kSharedContactsKey = "phone_spoiler.shared_contacts";

void MigrateLegacySettings() {
	const auto path = cWorkingDir()
		+ u"tdata/vibegram_phone_spoiler.ini"_q;
	if (!QFileInfo::exists(path)) {
		return;
	}
	auto settings = QSettings(path, QSettings::IniFormat);
	auto ok = true;
	if (!Mod::Storage::ConfigContains(kMyNumberKey)) {
		ok = Mod::Storage::ConfigSet(
			kMyNumberKey,
			settings.value(u"my_number"_q, false).toBool()) && ok;
	}
	if (!Mod::Storage::ConfigContains(kOtherNumbersKey)) {
		ok = Mod::Storage::ConfigSet(
			kOtherNumbersKey,
			settings.value(u"other_numbers"_q, false).toBool()) && ok;
	}
	if (!Mod::Storage::ConfigContains(kSharedContactsKey)) {
		ok = Mod::Storage::ConfigSet(
			kSharedContactsKey,
			settings.value(
				u"shared_contacts"_q,
				false).toBool()) && ok;
	}
	if (ok) {
		QFile::remove(path);
	}
}

[[nodiscard]] Logic::Selection LoadSelection() {
	MigrateLegacySettings();
	return Logic::Selection{
		.myNumber = Mod::Storage::ConfigBool(kMyNumberKey, false),
		.otherNumbers = Mod::Storage::ConfigBool(
			kOtherNumbersKey,
			false),
		.sharedContacts = Mod::Storage::ConfigBool(
			kSharedContactsKey,
			false),
	};
}

void SaveSelection(Logic::Selection selection) {
	Mod::Storage::ConfigSet(kMyNumberKey, selection.myNumber);
	Mod::Storage::ConfigSet(kOtherNumbersKey, selection.otherNumbers);
	Mod::Storage::ConfigSet(kSharedContactsKey, selection.sharedContacts);
}

[[nodiscard]] rpl::variable<Logic::Selection> &SelectionVariable() {
	static auto result = std::make_unique<rpl::variable<Logic::Selection>>(
		LoadSelection());
	return *result;
}

[[nodiscard]] TextWithEntities SpoilPhoneDigits(TextWithEntities text) {
	if (text.text.isEmpty()
		|| StreamerMode::MaskingUtils::HasSpoiler(text)) {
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
