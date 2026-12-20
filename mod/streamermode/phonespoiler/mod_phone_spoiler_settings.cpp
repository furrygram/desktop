/*
This file is part of a custom tdesktop modification.
It is kept outside the official Telegram source tree.
*/
#include "mod/streamermode/phonespoiler/mod_phone_spoiler.h"

#include "mod/localization/mod_localization.h"
#include "mod/streamermode/masking_settings_ui.h"

#include "rpl/rpl.h"

namespace Mod::PhoneSpoiler {
namespace {

[[nodiscard]] QString Title() {
	return Localization::Tr(Localization::String::HidePhoneNumbers);
}

[[nodiscard]] StreamerMode::MaskingUi::State ToUiState(
		Logic::Selection selection) {
	return {
		.any = Logic::Any(selection),
		.count = Logic::Count(selection),
		.checked = {
			selection.myNumber,
			selection.otherNumbers,
			selection.sharedContacts,
		},
	};
}

} // namespace

void AddSettings(Settings::Builder::SectionBuilder &builder) {
	StreamerMode::MaskingUi::AddSettings(builder, {
		.title = Title(),
		.total = 3,
		.categories = {
			Localization::Tr(Localization::String::MyPhoneNumber),
			Localization::Tr(Localization::String::OtherUsersPhoneNumbers),
			Localization::Tr(Localization::String::SharedContacts),
		},
		.initial = ToUiState(CurrentSelection()),
		.state = [] {
			return SelectionValue() | rpl::map([](
					const Logic::Selection &selection) {
				return ToUiState(selection);
			});
		},
		.setAll = [](bool all) {
			SetSelection(all ? Logic::All() : Logic::None());
		},
		.toggleCategory = [](int index) {
			const auto category = (index == 0)
				? Logic::Category::MyNumber
				: (index == 1)
				? Logic::Category::OtherNumbers
				: Logic::Category::SharedContacts;
			const auto selection = CurrentSelection();
			SetSelection(Logic::With(
				selection,
				category,
				!Logic::Selected(selection, category)));
		},
		.search = {
			.id = u"vibegram/hide_phone_numbers"_q,
			.title = Title(),
			.keywords = {
				u"phone"_q,
				u"number"_q,
				u"spoiler"_q,
				u"hide"_q,
				u"vibegram"_q,
			},
		},
	});
}

} // namespace Mod::PhoneSpoiler
