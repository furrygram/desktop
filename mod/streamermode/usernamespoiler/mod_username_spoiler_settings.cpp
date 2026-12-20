/*
This file is part of a custom tdesktop modification.
It is kept outside the official Telegram source tree.
*/
#include "mod/streamermode/usernamespoiler/mod_username_spoiler.h"

#include "mod/localization/mod_localization.h"
#include "mod/streamermode/masking_settings_ui.h"

#include "base/basic_types.h"
#include "settings/settings_builder.h"
#include "ui/widgets/checkbox.h"
#include "ui/widgets/buttons.h"
#include "ui/wrap/slide_wrap.h"
#include "ui/wrap/vertical_layout.h"

#include "styles/style_boxes.h"
#include "styles/style_edit_peer_members.h"
#include "styles/style_info.h"
#include "styles/style_settings.h"
#include "styles/style_widgets.h"

#include <QtCore/QString>

#include <algorithm>

namespace Mod::UsernameSpoiler {
namespace {

using namespace Settings::Builder;

constexpr auto kCounterTotal = 2;

[[nodiscard]] QString Title() {
	return Localization::Tr(Localization::String::HideUsernames);
}

[[nodiscard]] TextWithEntities HeaderText(Logic::Selection selection) {
	return StreamerMode::MaskingUi::HeaderText(
		Title(),
		Logic::Count(selection),
		kCounterTotal);
}

} // namespace

void AddSettings(SectionBuilder &builder) {
	builder.add([](const WidgetContext &ctx) -> SectionBuilder::WidgetToAdd {
		auto layout = object_ptr<Ui::VerticalLayout>(ctx.container);
		auto headerText = layout->lifetime().make_state<
			rpl::variable<TextWithEntities>>(HeaderText(CurrentSelection()));
		auto header = object_ptr<Ui::SettingsButton>(
			layout.get(),
			headerText->value(),
			st::powerSavingButtonNoIcon);
		const auto headerRaw = header.data();

		auto padding = st::powerSavingButtonNoIcon.padding;
		padding.setRight(padding.right() + st::rightsButtonToggleWidth);
		headerRaw->setPaddingOverride(padding);

		auto wrap = object_ptr<Ui::SlideWrap<Ui::VerticalLayout>>(
			layout.get(),
			object_ptr<Ui::VerticalLayout>(layout.get()));
		const auto wrapRaw = wrap.data();
		const auto inner = wrapRaw->entity();

		auto arrow = Ui::CreateChild<StreamerMode::MaskingUi::ExpandArrow>(headerRaw);
		auto checkView = headerRaw->lifetime().make_state<Ui::ToggleView>(
			st::powerSavingButtonNoIcon.toggle,
			Logic::Any(CurrentSelection()),
			Fn<void()>());
		auto toggleArea = Ui::CreateChild<StreamerMode::MaskingUi::ToggleArea>(
			headerRaw,
			checkView);
		checkView->setUpdateCallback([=] { toggleArea->update(); });

		const auto placeArrow = [=] {
			const auto selection = CurrentSelection();
			const auto plain = Title()
				+ u"  "_q
				+ QString::number(Logic::Count(selection))
				+ u'/'
				+ QString::number(kCounterTotal);
			const auto textWidth =
				st::powerSavingButtonNoIcon.style.font->width(plain);
			const auto left = std::min(
				st::powerSavingButtonNoIcon.padding.left() + textWidth,
				headerRaw->width()
					- st::rightsButtonToggleWidth
					- arrow->width());
			arrow->moveToLeft(
				std::max(st::powerSavingButtonNoIcon.padding.left(), left),
				(headerRaw->height() - arrow->height()) / 2);
		};

		rpl::combine(
			headerRaw->widthValue(),
			headerRaw->heightValue()
		) | rpl::on_next([=](int width, int height) {
			toggleArea->setGeometry(
				width - st::rightsButtonToggleWidth,
				0,
				st::rightsButtonToggleWidth,
				height);
			placeArrow();
		}, headerRaw->lifetime());

		auto myCheckbox = inner->add(
			object_ptr<Ui::Checkbox>(
				inner,
				Localization::Tr(
					Localization::String::MyUsername),
				Logic::Selected(
					CurrentSelection(),
					Logic::Category::MyUsername),
				st::settingsCheckbox),
			StreamerMode::MaskingUi::CheckboxPadding());
		auto othersCheckbox = inner->add(
			object_ptr<Ui::Checkbox>(
				inner,
				Localization::Tr(
					Localization::String::OtherUsersUsernames),
				Logic::Selected(
					CurrentSelection(),
					Logic::Category::OtherUsernames),
				st::settingsCheckbox),
			StreamerMode::MaskingUi::CheckboxPadding());

		const auto addCategoryClick = [&](
				not_null<Ui::Checkbox*> checkbox,
				Logic::Category category) {
			StreamerMode::MaskingUi::AddRowClick(inner, checkbox, [=] {
				const auto selection = CurrentSelection();
				SetSelection(Logic::With(
					selection,
					category,
					!Logic::Selected(selection, category)));
			});
		};
		addCategoryClick(myCheckbox, Logic::Category::MyUsername);
		addCategoryClick(othersCheckbox, Logic::Category::OtherUsernames);

		wrapRaw->hide(anim::type::instant);
		layout->add(std::move(header));
		layout->add(std::move(wrap));

		headerRaw->addClickHandler([=] {
			wrapRaw->toggle(!wrapRaw->toggled(), anim::type::normal);
		});
		toggleArea->setClickedCallback([=] {
			const auto selectAll = !Logic::Any(CurrentSelection());
			SetSelection(selectAll ? Logic::All() : Logic::None());
		});
		wrapRaw->toggledValue(
		) | rpl::on_next([=](bool expanded) {
			arrow->setExpanded(expanded);
		}, arrow->lifetime());
		SelectionValue(
		) | rpl::on_next([=](const Logic::Selection &selection) {
			*headerText = HeaderText(selection);
			checkView->setChecked(
				Logic::Any(selection),
				anim::type::normal);
			myCheckbox->setChecked(
				selection.myUsername,
				Ui::Checkbox::NotifyAboutChange::DontNotify);
			othersCheckbox->setChecked(
				selection.otherUsernames,
				Ui::Checkbox::NotifyAboutChange::DontNotify);
			placeArrow();
		}, headerRaw->lifetime());

		return {
			.widget = std::move(layout),
			.margin = style::margins(),
			.align = style::al_top,
		};
	}, [] {
		return SearchEntry{
			.id = u"vibegram/hide_usernames"_q,
			.title = Title(),
			.keywords = {
				u"username"_q,
				u"nickname"_q,
				u"spoiler"_q,
				u"hide"_q,
				u"vibegram"_q,
			},
		};
	});
}

} // namespace Mod::UsernameSpoiler
