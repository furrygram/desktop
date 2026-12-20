/*
This file is part of a custom tdesktop modification.
It is kept outside the official Telegram source tree.
*/
#include "mod/streamermode/usernamespoiler/mod_username_spoiler.h"

#include "mod/localization/mod_localization.h"
#include "mod/streamermode/masking_settings_ui.h"

#include "rpl/rpl.h"

namespace Mod::UsernameSpoiler {
namespace {

[[nodiscard]] QString Title() {
	return Localization::Tr(Localization::String::HideUsernames);
}

[[nodiscard]] StreamerMode::MaskingUi::State ToUiState(
		Logic::Selection selection) {
	return {
		.any = Logic::Any(selection),
		.count = Logic::Count(selection),
		.checked = {
			selection.myUsername,
			selection.otherUsernames,
		},
	};
}

} // namespace

void AddSettings(Settings::Builder::SectionBuilder &builder) {
	StreamerMode::MaskingUi::AddSettings(builder, {
		.title = Title(),
		.total = 2,
		.categories = {
			Localization::Tr(Localization::String::MyUsername),
			Localization::Tr(Localization::String::OtherUsersUsernames),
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
				? Logic::Category::MyUsername
				: Logic::Category::OtherUsernames;
			const auto selection = CurrentSelection();
			SetSelection(Logic::With(
				selection,
				category,
				!Logic::Selected(selection, category)));
		},
		.search = {
			.id = u"vibegram/hide_usernames"_q,
			.title = Title(),
			.keywords = {
				u"username"_q,
				u"nickname"_q,
				u"spoiler"_q,
				u"hide"_q,
				u"vibegram"_q,
			},
		},
	});
}

} // namespace Mod::UsernameSpoiler
