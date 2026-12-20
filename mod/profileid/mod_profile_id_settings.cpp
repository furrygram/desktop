/*
This file is part of a custom tdesktop modification.
It is kept outside the official Telegram source tree.
*/
#include "mod/profileid/mod_profile_id.h"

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

namespace Mod::ProfileId {
namespace {

using namespace Settings::Builder;

constexpr auto kTitle = "Show profile ID";

[[nodiscard]] style::margins CheckboxPadding() {
	auto padding = st::settingsCheckboxPadding;
	padding.setLeft(padding.left() + st::settingsCheckboxesSkip);
	return padding;
}

[[nodiscard]] QString ModeName(Logic::Mode mode) {
	switch (mode) {
	case Logic::Mode::Telegram: return u"Telegram API"_q;
	case Logic::Mode::Bot: return u"Bot API"_q;
	case Logic::Mode::Both: return u"Both"_q;
	}
	return {};
}

[[nodiscard]] QString PlainHeader(Logic::State state) {
	return QString::fromLatin1(kTitle) + u"  "_q + ModeName(state.mode);
}

[[nodiscard]] TextWithEntities HeaderText(Logic::State state) {
	auto result = tr::marked(QString::fromLatin1(kTitle));
	result.append(tr::bold(u"  "_q + ModeName(state.mode)));
	return result;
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
			rpl::variable<TextWithEntities>>(HeaderText(CurrentState()));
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
			false,
			Fn<void()>());
		auto toggleArea = Ui::CreateChild<ToggleArea>(headerRaw, checkView);
		checkView->setUpdateCallback([=] { toggleArea->update(); });

		const auto placeArrow = [=] {
			const auto plain = PlainHeader(CurrentState());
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

		auto telegramCheckbox = inner->add(
			object_ptr<Ui::Checkbox>(
				inner,
				u"Telegram API"_q,
				CurrentState().mode == Logic::Mode::Telegram,
				st::settingsCheckbox),
			CheckboxPadding());
		auto botCheckbox = inner->add(
			object_ptr<Ui::Checkbox>(
				inner,
				u"Bot API"_q,
				CurrentState().mode == Logic::Mode::Bot,
				st::settingsCheckbox),
			CheckboxPadding());
		auto bothCheckbox = inner->add(
			object_ptr<Ui::Checkbox>(
				inner,
				u"Both"_q,
				CurrentState().mode == Logic::Mode::Both,
				st::settingsCheckbox),
			CheckboxPadding());
		auto spoilerCheckbox = inner->add(
			object_ptr<Ui::Checkbox>(
				inner,
				u"Spoiler"_q,
				CurrentState().spoiler,
				st::settingsCheckbox),
			CheckboxPadding());

		const auto addRowClick = [&](not_null<Ui::Checkbox*> checkbox,
				Fn<void(Logic::State&)> action) {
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
				auto state = CurrentState();
				action(state);
				SetState(state);
			});
		};
		addRowClick(telegramCheckbox, [](Logic::State &state) {
			state.mode = Logic::Mode::Telegram;
		});
		addRowClick(botCheckbox, [](Logic::State &state) {
			state.mode = Logic::Mode::Bot;
		});
		addRowClick(bothCheckbox, [](Logic::State &state) {
			state.mode = Logic::Mode::Both;
		});
		addRowClick(spoilerCheckbox, [](Logic::State &state) {
			state.spoiler = !state.spoiler;
		});

		wrapRaw->hide(anim::type::instant);
		layout->add(std::move(header));
		layout->add(std::move(wrap));

		headerRaw->addClickHandler([=] {
			wrapRaw->toggle(!wrapRaw->toggled(), anim::type::normal);
		});
		toggleArea->setClickedCallback([=] {
			auto state = CurrentState();
			state.enabled = !state.enabled;
			SetState(state);
		});
		wrapRaw->toggledValue(
		) | rpl::on_next([=](bool expanded) {
			arrow->setExpanded(expanded);
		}, arrow->lifetime());
		StateValue(
		) | rpl::on_next([=](const Logic::State &state) {
			*headerText = HeaderText(state);
			checkView->setChecked(state.enabled, anim::type::normal);
			telegramCheckbox->setChecked(
				state.mode == Logic::Mode::Telegram,
				Ui::Checkbox::NotifyAboutChange::DontNotify);
			botCheckbox->setChecked(
				state.mode == Logic::Mode::Bot,
				Ui::Checkbox::NotifyAboutChange::DontNotify);
			bothCheckbox->setChecked(
				state.mode == Logic::Mode::Both,
				Ui::Checkbox::NotifyAboutChange::DontNotify);
			spoilerCheckbox->setChecked(
				state.spoiler,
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
			.id = SettingsControlId(),
			.title = QString::fromLatin1(kTitle),
			.keywords = {
				u"profile"_q,
				u"id"_q,
				u"peer"_q,
				u"api"_q,
				u"bot"_q,
				u"telegram"_q,
				u"spoiler"_q,
				u"vibegram"_q,
			},
		};
	});
}

} // namespace Mod::ProfileId
