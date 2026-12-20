/*
This file is part of a custom tdesktop modification.
It is kept outside the official Telegram source tree.
*/
#pragma once

#include "base/basic_types.h"
#include "ui/effects/animations.h"
#include "ui/rp_widget.h"
#include "ui/text/text_entity.h"
#include "ui/widgets/buttons.h"

#include "styles/style_widgets.h"

#include <QtCore/QString>

class QPainter;

namespace Ui {
class AbstractCheckView;
class Checkbox;
class VerticalLayout;
} // namespace Ui

namespace Mod::StreamerMode::MaskingUi {

[[nodiscard]] style::margins CheckboxPadding();
[[nodiscard]] TextWithEntities HeaderText(
	const QString &title,
	int count,
	int total);

class ExpandArrow final : public Ui::RpWidget {
public:
	explicit ExpandArrow(QWidget *parent);

	void setExpanded(bool expanded);
	void finishAnimating();

protected:
	void paintEvent(QPaintEvent *) override;

private:
	Ui::Animations::Simple _animation;
	bool _expanded = false;
};

class ToggleArea final : public Ui::AbstractButton {
public:
	ToggleArea(
		QWidget *parent,
		not_null<Ui::AbstractCheckView*> view);

protected:
	void paintEvent(QPaintEvent *) override;

private:
	const not_null<Ui::AbstractCheckView*> _view;
};

void AddRowClick(
	not_null<Ui::VerticalLayout*> inner,
	not_null<Ui::Checkbox*> checkbox,
	Fn<void()> onToggle);

} // namespace Mod::StreamerMode::MaskingUi
