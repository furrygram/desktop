/*
This file is part of a custom tdesktop modification.
It is kept outside the official Telegram source tree.
*/
#include "mod/localization/mod_localization.h"
#include "mod/profileid/mod_profile_id.h"

#include "settings/settings_builder.h"
#include "ui/boxes/single_choice_box.h"
#include "ui/layers/generic_box.h"
#include "ui/widgets/checkbox.h"
#include "window/window_session_controller.h"

#include "styles/style_settings.h"

#include <QtCore/QString>

#include <vector>

namespace Mod::ProfileId {
namespace {

using namespace Settings::Builder;

[[nodiscard]] QString Title() {
	return Localization::Tr(Localization::String::ShowDialogId);
}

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

void AddSettings(SectionBuilder &builder) {
	const auto controller = builder.controller();
	builder.addButton({
		.id = SettingsControlId(),
		.title = rpl::single(Title()),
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
					.title = rpl::single(Title()),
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
			u"spoiler"_q,
			u"vibegram"_q,
			u"диалог"_q,
			u"спойлер"_q,
		},
	});

	const auto spoiler = builder.addCheckbox({
		.id = u"vibegram/show_profile_id_spoiler"_q,
		.title = rpl::single(
			Localization::Tr(Localization::String::Spoiler)),
		.checked = CurrentState().spoiler,
		.keywords = {
			u"spoiler"_q,
			u"profile"_q,
			u"id"_q,
			u"vibegram"_q,
			u"спойлер"_q,
		},
		.shown = StateValue() | rpl::map([](const Logic::State &state) {
			return state.mode != Logic::Mode::Hidden;
		}),
	});
	if (spoiler) {
		spoiler->checkedChanges() | rpl::on_next([=](bool checked) {
			auto state = CurrentState();
			if (state.spoiler == checked) {
				return;
			}
			state.spoiler = checked;
			SetState(state);
		}, spoiler->lifetime());
		StateValue() | rpl::on_next([=](const Logic::State &state) {
			spoiler->setChecked(
				state.spoiler,
				Ui::Checkbox::NotifyAboutChange::DontNotify);
		}, spoiler->lifetime());
	}
}

} // namespace Mod::ProfileId
