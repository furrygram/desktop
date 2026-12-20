/*
This file is part of a custom tdesktop modification.
It is kept outside the official Telegram source tree.
*/
#include "mod/localization/mod_localization.h"
#include "mod/profileid/mod_profile_id.h"

#include "settings/settings_builder.h"
#include "ui/boxes/single_choice_box.h"
#include "ui/layers/generic_box.h"
#include "window/window_session_controller.h"

#include "styles/style_settings.h"

#include <QtCore/QString>

#include <vector>

namespace Mod::ProfileId {
namespace {

using namespace Settings::Builder;

[[nodiscard]] QString ModeLabel(Logic::Mode mode) {
	using Localization::String;
	switch (mode) {
	case Logic::Mode::Hidden:
		return Localization::Tr(String::ModeHidden);
	case Logic::Mode::Telegram:
		return Localization::Tr(String::TelegramApi);
	case Logic::Mode::BotApi:
		return Localization::Tr(String::BotApi);
	}
	return {};
}

} // namespace

void AddDisplaySettings(SectionBuilder &builder) {
	const auto controller = builder.controller();
	const auto title = Localization::Tr(Localization::String::ShowDialogId);
	builder.addButton({
		.id = SettingsControlId(),
		.title = rpl::single(title),
		.st = &st::settingsButtonNoIcon,
		.label = StateValue() | rpl::map([](const Logic::State &state) {
			return ModeLabel(state.mode);
		}),
		.onClick = [=] {
			if (!controller) {
				return;
			}
			auto options = std::vector<QString>{
				ModeLabel(Logic::Mode::Hidden),
				ModeLabel(Logic::Mode::Telegram),
				ModeLabel(Logic::Mode::BotApi),
			};
			controller->show(Box([=](not_null<Ui::GenericBox*> box) {
				SingleChoiceBox(box, {
					.title = rpl::single(title),
					.options = options,
					.initialSelection = int(CurrentState().mode),
					.callback = [](int index) {
						auto state = CurrentState();
						state.mode = static_cast<Logic::Mode>(index);
						SetState(state);
					},
				});
			}));
		},
		.keywords = {
			u"profile"_q,
			u"id"_q,
			u"dialog"_q,
			u"peer"_q,
			u"bot"_q,
			u"telegram"_q,
			u"vibegram"_q,
			u"диалог"_q,
		},
	});
}

void AddMaskingSettings(SectionBuilder &builder) {
	builder.addButton({
		.id = u"vibegram/mask_profile_id"_q,
		.title = rpl::single(
			Localization::Tr(Localization::String::DialogIdLabel)),
		.st = &st::settingsButtonNoIcon,
		.toggled = StateValue() | rpl::map([](const Logic::State &state) {
			return state.spoiler;
		}),
		.onClick = [] {
			auto state = CurrentState();
			state.spoiler = !state.spoiler;
			SetState(state);
		},
		.keywords = {
			u"id"_q,
			u"dialog"_q,
			u"spoiler"_q,
			u"mask"_q,
			u"hide"_q,
			u"vibegram"_q,
			u"маскировка"_q,
			u"спойлер"_q,
		},
	});
}

} // namespace Mod::ProfileId
