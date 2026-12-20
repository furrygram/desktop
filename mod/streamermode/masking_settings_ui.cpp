/*
This file is part of a custom tdesktop modification.
It is kept outside the official Telegram source tree.
*/
#include "mod/streamermode/masking_settings_ui.h"

#include "lang/lang_text_entity.h"
#include "rpl/rpl.h"
#include "ui/painter.h"
#include "ui/widgets/checkbox.h"
#include "ui/wrap/vertical_layout.h"

#include "styles/style_boxes.h"
#include "styles/style_edit_peer_members.h"
#include "styles/style_info.h"
#include "styles/style_settings.h"
#include "styles/style_widgets.h"

#include <QtGui/QPainter>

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

} // namespace Mod::StreamerMode::MaskingUi
