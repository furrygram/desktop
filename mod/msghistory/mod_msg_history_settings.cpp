/*
This file is part of a custom tdesktop modification.
It is kept outside the official Telegram source tree.
*/
#include "mod/msghistory/mod_msg_history.h"

#include "mod/deletedsaver/mod_deleted_saver_ui.h"
#include "mod/localization/mod_localization.h"

#include "lang/lang_keys.h"
#include "settings/settings_builder.h"
#include "ui/layers/generic_box.h"
#include "ui/widgets/fields/input_field.h"
#include "window/window_session_controller.h"

#include "styles/style_boxes.h"
#include "styles/style_settings.h"

#include <QtCore/QString>

namespace Mod::MessageHistory {
namespace {

using namespace ::Settings::Builder;

[[nodiscard]] rpl::producer<bool> ToggleValue(bool Settings::*member) {
	return SettingsValue()
		| rpl::map([=](const Settings &settings) {
			return settings.*member;
		});
}

void ShowEditMarkBox(
		not_null<Window::SessionController*> controller,
		const QString &title,
		const QString &initial,
		Fn<void(const QString &)> save,
		Fn<void()> reset) {
	controller->show(Box([=](not_null<Ui::GenericBox*> box) {
		box->setTitle(title);
		const auto field = box->addRow(
			object_ptr<Ui::InputField>(
				box,
				st::customBadgeField,
				rpl::single(QString()),
				initial),
			st::boxRowPadding);
		field->setMaxLength(32);
		box->addSkip(st::boxRowPadding.bottom());
		box->addButton(
			rpl::single(Localization::Tr(
				Localization::String::EditMarkSave)),
			[=] {
				save(field->getLastText());
				box->closeBox();
			});
		box->addButton(
			rpl::single(Localization::Tr(
				Localization::String::EditMarkReset)),
			[=] {
				reset();
				box->closeBox();
			});
		box->addButton(tr::lng_cancel(), [=] {
			box->closeBox();
		});
		box->setFocusCallback([=] {
			field->setFocus();
		});
	}));
}

} // namespace

void AddSettings(::Settings::Builder::SectionBuilder &builder) {
	const auto controller = builder.controller();

	builder.addSkip();
	builder.addSubsectionTitle(rpl::single(
		Localization::Tr(Localization::String::SavingSection)));
	builder.addButton({
		.id = u"vibegram/msghistory_save_deleted"_q,
		.title = rpl::single(Localization::Tr(
			Localization::String::SaveDeletedMessages)),
		.st = &st::settingsButtonNoIcon,
		.toggled = ToggleValue(&Settings::saveDeleted),
		.onClick = [] {
			SetSaveDeleted(!GetSettings().saveDeleted);
		},
		.keywords = {
			u"deleted"_q,
			u"history"_q,
			u"save"_q,
			u"message"_q,
			u"vibegram"_q,
		},
	});
	builder.addButton({
		.id = u"vibegram/msghistory_save_edits"_q,
		.title = rpl::single(Localization::Tr(
			Localization::String::SaveEditHistory)),
		.st = &st::settingsButtonNoIcon,
		.toggled = ToggleValue(&Settings::saveEdits),
		.onClick = [] {
			SetSaveEdits(!GetSettings().saveEdits);
		},
		.keywords = {
			u"edit"_q,
			u"history"_q,
			u"save"_q,
			u"message"_q,
			u"vibegram"_q,
		},
	});
	builder.addButton({
		.id = u"vibegram/msghistory_save_bots"_q,
		.title = rpl::single(Localization::Tr(
			Localization::String::SaveInBotDialogs)),
		.st = &st::settingsButtonNoIcon,
		.toggled = ToggleValue(&Settings::saveForBots),
		.onClick = [] {
			SetSaveForBots(!GetSettings().saveForBots);
		},
		.keywords = {
			u"bot"_q,
			u"bots"_q,
			u"dialog"_q,
			u"save"_q,
			u"vibegram"_q,
		},
	});

	builder.addSkip();
	builder.addDivider();

	Mod::DeletedSaver::AddSettings(builder);

	builder.addSkip();
	builder.addSubsectionTitle(rpl::single(
		Localization::Tr(Localization::String::AppearanceSection)));
	builder.addButton({
		.id = u"vibegram/msghistory_replace_icons"_q,
		.title = rpl::single(Localization::Tr(
			Localization::String::ReplaceMarksWithIcons)),
		.st = &st::settingsButtonNoIcon,
		.toggled = ToggleValue(&Settings::replaceMarksWithIcons),
		.onClick = [] {
			SetReplaceMarksWithIcons(
				!GetSettings().replaceMarksWithIcons);
		},
		.keywords = {
			u"icon"_q,
			u"mark"_q,
			u"deleted"_q,
			u"edited"_q,
			u"vibegram"_q,
		},
	});
	builder.scope([&] {
		builder.addButton({
			.id = u"vibegram/msghistory_deleted_mark"_q,
			.title = rpl::single(Localization::Tr(
				Localization::String::DeletedMarkText)),
			.st = &st::settingsButtonNoIcon,
			.label = SettingsValue()
				| rpl::map([](const Settings &settings) {
					return settings.deletedMark.trimmed().isEmpty()
						? u"??"_q
						: settings.deletedMark;
				}),
			.onClick = [=] {
				ShowEditMarkBox(
					controller,
					Localization::Tr(
						Localization::String::DeletedMarkText),
					GetSettings().deletedMark,
					[](const QString &value) {
						SetDeletedMark(value);
					},
					[] {
						ResetDeletedMark();
					});
			},
			.keywords = {
				u"deleted"_q,
				u"mark"_q,
				u"label"_q,
				u"vibegram"_q,
			},
		});
		builder.addButton({
			.id = u"vibegram/msghistory_edited_mark"_q,
			.title = rpl::single(Localization::Tr(
				Localization::String::EditedMarkText)),
			.st = &st::settingsButtonNoIcon,
			.label = SettingsValue()
				| rpl::map([](const Settings &settings) {
					return settings.editedMark.trimmed().isEmpty()
						? Localization::Tr(
							Localization::String::DefaultEditedMark)
						: settings.editedMark;
				}),
			.onClick = [=] {
				ShowEditMarkBox(
					controller,
					Localization::Tr(
						Localization::String::EditedMarkText),
					GetSettings().editedMark,
					[](const QString &value) {
						SetEditedMark(value);
					},
					[] {
						ResetEditedMark();
					});
			},
			.keywords = {
				u"edited"_q,
				u"mark"_q,
				u"label"_q,
				u"vibegram"_q,
			},
		});
	}, SettingsValue() | rpl::map([](const Settings &settings) {
		return !settings.replaceMarksWithIcons;
	}));
	builder.addButton({
		.id = u"vibegram/msghistory_translucent_deleted"_q,
		.title = rpl::single(Localization::Tr(
			Localization::String::TranslucentDeleted)),
		.st = &st::settingsButtonNoIcon,
		.toggled = ToggleValue(&Settings::translucentDeleted),
		.onClick = [] {
			SetTranslucentDeleted(!GetSettings().translucentDeleted);
		},
		.keywords = {
			u"translucent"_q,
			u"transparent"_q,
			u"deleted"_q,
			u"opacity"_q,
			u"vibegram"_q,
		},
	});
	builder.addSkip();
}

} // namespace Mod::MessageHistory
