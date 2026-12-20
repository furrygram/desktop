/*
This file is part of a custom tdesktop modification.
It is kept outside the official Telegram source tree.
*/
#include "mod/streamermode/masking_settings_ui.h"

#include "lang/lang_text_entity.h"
#include "rpl/rpl.h"
#include "ui/painter.h"
#include "ui/qt_object_factory.h"
#include "ui/widgets/checkbox.h"
#include "ui/wrap/slide_wrap.h"
#include "ui/wrap/vertical_layout.h"

#include "styles/style_boxes.h"
#include "styles/style_edit_peer_members.h"
#include "styles/style_info.h"
#include "styles/style_settings.h"
#include "styles/style_widgets.h"

#include <QtGui/QPainter>

#include <algorithm>
#include <optional>
#include <utility>

namespace Mod::StreamerMode::MaskingUi {

style::margins CheckboxPadding() {
	auto padding = st::settingsCheckboxPadding;
	padding.setLeft(padding.left() + st::settingsCheckboxesSkip);
	return padding;
}

TextWithEntities HeaderText(
		const QString &title,
		int count,
		int total) {
	auto result = tr::marked(title);
	const auto counter = u"  "_q
		+ QString::number(count)
		+ u'/'
		+ QString::number(total);
	return result.append(tr::bold(counter));
}

ExpandArrow::ExpandArrow(QWidget *parent)
: Ui::RpWidget(parent) {
	resize(st::permissionsExpandIcon.size());
	setAttribute(Qt::WA_TransparentForMouseEvents);
}

void ExpandArrow::setExpanded(bool expanded) {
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

void ExpandArrow::finishAnimating() {
	_animation.stop();
	update();
}

void ExpandArrow::paintEvent(QPaintEvent *) {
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

ToggleArea::ToggleArea(
	QWidget *parent,
	not_null<Ui::AbstractCheckView*> view)
: Ui::AbstractButton(parent)
, _view(view) {
	setPointerCursor(true);
}

void ToggleArea::paintEvent(QPaintEvent *) {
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

void AddRowClick(
		not_null<Ui::VerticalLayout*> inner,
		not_null<Ui::Checkbox*> checkbox,
		Fn<void()> onToggle) {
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
	ripple->setClickedCallback(std::move(onToggle));
}

void AddSettings(
		Settings::Builder::SectionBuilder &builder,
		SettingsConfig config) {
	using namespace Settings::Builder;

	auto search = config.search;
	builder.add([config = std::move(config)](
			const WidgetContext &ctx) -> SectionBuilder::WidgetToAdd {
		auto layout = object_ptr<Ui::VerticalLayout>(ctx.container);
		auto headerText = layout->lifetime().make_state<
			rpl::variable<TextWithEntities>>(
				HeaderText(
					config.title,
					config.initial.count,
					config.total));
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
			config.initial.any,
			Fn<void()>());
		auto toggleArea = Ui::CreateChild<ToggleArea>(headerRaw, checkView);
		checkView->setUpdateCallback([=] { toggleArea->update(); });

		const auto count = layout->lifetime().make_state<int>(
			config.initial.count);
		const auto any = layout->lifetime().make_state<bool>(
			config.initial.any);
		const auto placeArrow = [=] {
			const auto plain = config.title
				+ u"  "_q
				+ QString::number(*count)
				+ u'/'
				+ QString::number(config.total);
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

		auto checkboxes = std::vector<Ui::Checkbox*>();
		checkboxes.reserve(config.categories.size());
		for (auto i = 0; i != int(config.categories.size()); ++i) {
			const auto checked = (i < int(config.initial.checked.size()))
				? config.initial.checked[i]
				: false;
			const auto checkbox = inner->add(
				object_ptr<Ui::Checkbox>(
					inner,
					config.categories[i],
					checked,
					st::settingsCheckbox),
				CheckboxPadding());
			checkboxes.push_back(checkbox);
			const auto toggleCategory = config.toggleCategory;
			AddRowClick(inner, checkbox, [=] {
				if (toggleCategory) {
					toggleCategory(i);
				}
			});
		}

		wrapRaw->hide(anim::type::instant);
		layout->add(std::move(header));
		layout->add(std::move(wrap));

		headerRaw->addClickHandler([=] {
			wrapRaw->toggle(!wrapRaw->toggled(), anim::type::normal);
		});
		const auto setAll = config.setAll;
		toggleArea->setClickedCallback([=] {
			if (setAll) {
				setAll(!*any);
			}
		});
		wrapRaw->toggledValue(
		) | rpl::on_next([=](bool expanded) {
			arrow->setExpanded(expanded);
		}, arrow->lifetime());
		if (config.state) {
			config.state() | rpl::on_next([=](State state) {
				*count = state.count;
				*any = state.any;
				*headerText = HeaderText(
					config.title,
					state.count,
					config.total);
				checkView->setChecked(
					state.any,
					anim::type::normal);
				for (auto i = 0; i != int(checkboxes.size()); ++i) {
					const auto checked = (i < int(state.checked.size()))
						? state.checked[i]
						: false;
					checkboxes[i]->setChecked(
						checked,
						Ui::Checkbox::NotifyAboutChange::DontNotify);
				}
				placeArrow();
			}, headerRaw->lifetime());
		}

		return {
			.widget = std::move(layout),
			.margin = style::margins(),
			.align = style::al_top,
		};
	}, [search = std::move(search)] {
		return search;
	});
}

} // namespace Mod::StreamerMode::MaskingUi
