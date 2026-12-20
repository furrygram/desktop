/*
This file is part of a custom tdesktop modification.
It is kept outside the official Telegram source tree.
*/
#pragma once

#include "mod/streamermode/phonespoiler/mod_phone_spoiler_logic.h"

#include "base/basic_types.h"
#include "rpl/rpl.h"
#include "ui/text/text_entity.h"

class UserData;

namespace Ui {
class FlatLabel;
} // namespace Ui

namespace Settings::Builder {
class SectionBuilder;
} // namespace Settings::Builder

namespace Mod::PhoneSpoiler {

[[nodiscard]] Logic::Selection CurrentSelection();
[[nodiscard]] rpl::producer<Logic::Selection> SelectionValue();
void SetSelection(Logic::Selection selection);

[[nodiscard]] rpl::producer<bool> SelfPhoneHiddenValue(
	not_null<UserData*> user);
[[nodiscard]] rpl::producer<TextWithEntities> DecorateMyPhoneValue(
	rpl::producer<TextWithEntities> phone);
[[nodiscard]] TextWithEntities DecoratePhoneNow(
	not_null<UserData*> user,
	TextWithEntities text);
[[nodiscard]] rpl::producer<TextWithEntities> DecoratePhoneValue(
	not_null<UserData*> user,
	rpl::producer<TextWithEntities> phone);
[[nodiscard]] rpl::producer<TextWithEntities> DecorateSelectedPhoneValue(
	bool self,
	rpl::producer<QString> phone);
[[nodiscard]] bool SharedContactPhonesHidden();
[[nodiscard]] TextWithEntities DecorateSharedContactPhone(
	TextWithEntities text);
void DecoratePhoneTitle(
	not_null<Ui::FlatLabel*> label,
	not_null<UserData*> user,
	QString title,
	QString phone);

void AddSettings(Settings::Builder::SectionBuilder &builder);

} // namespace Mod::PhoneSpoiler
