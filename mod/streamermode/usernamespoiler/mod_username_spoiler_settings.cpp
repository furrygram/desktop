/*
This file is part of a custom tdesktop modification.
It is kept outside the official Telegram source tree.
*/
#include "mod/streamermode/usernamespoiler/mod_username_spoiler.h"

#include "mod/localization/mod_localization.h"

#include "base/basic_types.h"
#include "lang/lang_text_entity.h"
#include "settings/settings_builder.h"
#include "ui/effects/animations.h"
#include "ui/painter.h"
#include "ui/widgets/buttons.h"
#include "ui/widgets/checkbox.h"
#include "ui/wrap/slide_wrap.h"
#include "ui/wrap/vertical_layout.h"

#include "styles/style_boxes.h"
#include "styles/style_edit_peer_members.h"
#include "styles/style_info.h"
#include "styles/style_settings.h"
#include "styles/style_widgets.h"

#include <QtCore/QString>

#include <algorithm>
#include <optional>

namespace Mod::UsernameSpoiler {
namespace {

using namespace Settings::Builder;

constexpr auto kCounterTotal = 2;

[[nodiscard]] QString Title() {
	return Localization::Tr(Localization::String::HideUsernames);
}

[[nodiscard]] style::margins CheckboxPadding() {
	auto padding = st::settingsCheckboxPadding;
	padding.setLeft(padding.left() + st::settingsCheckboxesSkip);
	return padding;
}

[[nodiscard]] TextWithEntities HeaderText(Logic::Selection selection) {
	auto result = tr::marked(Title());
	const auto count = u"  "_q
		+ QString::number(Logic::Count(selection))
		+ u'/'
		+ QString::number(kCounterTotal);
	return result.append(tr::bold(count));
}

class ExpandArrow final : public Ui::RpWidget {
public:
	explicit ExpandArrow(QWidget *parent)
	: Ui::RpWidget(parent) {
		resize(st::permissionsExpandIcon.size());
		setAttribute(Qt::WA_TransparentForMouseEvents);
	}

	void setExpanded(bool expanded) {
		if (_expanded == expanded) {
			return;
		}
		const auto from = _expanded ? 1. : 0.;
		const auto to = expanded ? 1. : 0.;
		_expanded = expanded;
		_animation.start(
			[=] { update(); },
			from,
			to,
			st::slideWrapDuration,
			anim::easeOutCubic);
	}

protected:
	void paintEvent(QPaintEvent *) override {
		auto p = QPainter(this);
		const auto progress = _animation.value(_expanded ? 1. : 0.);
		auto hq = std::optional<PainterHighQualityEnabler>();
		if (progress > 0.) {
			hq.emplace(p);
			const auto center = QPointF(
				st::permissionsExpandIcon.width() / 2.,
				st::permissionsExpandIcon.height() / 2.);
			p.translate(center);
			p.rotate(progress * 180.);
			p.translate(-center);
		}
		st::permissionsExpandIcon.paint(p, 0, 0, width());
	}

private:
	Ui::Animations::Simple _animation;
	bool _expanded = false;
};

class ToggleArea final : public Ui::AbstractButton {
public:
	ToggleArea(QWidget *parent, not_null<Ui::AbstractCheckView*> view)
	: Ui::AbstractButton(parent)
	, _view(view) {
		setPointerCursor(true);
	}

protected:
	void paintEvent(QPaintEvent *) override {
		auto p = QPainter(this);
		const auto separatorHeight = 2 * st::powerSavingButtonNoIcon.toggle.border
			+ st::powerSavingButtonNoIcon.toggle.diameter;
		p.fillRect(
			QRect(
				0,
				(height() - separatorHeight) / 2,
				st::lineWidth,
				separatorHeight),
			st::powerSavingButtonNoIcon.textBgOver);
		const auto size = _view->getSize();
		const auto left = width()
			- st::powerSavingButtonNoIcon.toggleSkip
			- size.width();
		_view->paint(
			p,
			left,
			(height() - size.height()) / 2,
			width());
	}

private:
	const not_null<Ui::AbstractCheckView*> _view;
};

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

		auto arrow = Ui::CreateChild<ExpandArrow>(headerRaw);
		auto checkView = headerRaw->lifetime().make_state<Ui::ToggleView>(
			st::powerSavingButtonNoIcon.toggle,
			Logic::Any(CurrentSelection()),
			Fn<void()>());
		auto toggleArea = Ui::CreateChild<ToggleArea>(headerRaw, checkView);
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
			CheckboxPadding());
		auto othersCheckbox = inner->add(
			object_ptr<Ui::Checkbox>(
				inner,
				Localization::Tr(
					Localization::String::OtherUsersUsernames),
				Logic::Selected(
					CurrentSelection(),
					Logic::Category::OtherUsernames),
				st::settingsCheckbox),
			CheckboxPadding());

		const auto addRowClick = [&](not_null<Ui::Checkbox*> checkbox,
				Logic::Category category) {
			auto ripple = Ui::CreateChild<Ui::RippleButton>(
				inner,
				st::defaultRippleAnimation);
			ripple->stackUnder(checkbox);
			checkbox->setAttribute(Qt::WA_TransparentForMouseEvents);
			rpl::combine(
				inner->widthValue(),
				checkbox->geometryValue()
			) | rpl::on_next([=](int width, const QRect &rect) {
				ripple->setGeometry(0, rect.y(), width, rect.height());
			}, ripple->lifetime());
			ripple->setClickedCallback([=] {
				const auto selection = CurrentSelection();
				SetSelection(Logic::With(
					selection,
					category,
					!Logic::Selected(selection, category)));
			});
		};
		addRowClick(myCheckbox, Logic::Category::MyUsername);
		addRowClick(othersCheckbox, Logic::Category::OtherUsernames);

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
