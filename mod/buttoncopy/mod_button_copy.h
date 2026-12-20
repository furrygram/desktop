/*
This file is part of a custom tdesktop modification.
It is kept outside the official Telegram source tree.
*/
#pragma once

#include "base/unique_qptr.h"
#include "mod/buttoncopy/mod_button_copy_logic.h"
#include "ui/click_handler.h"

#include <QtCore/QPoint>
#include <QtCore/QString>
#include <QtCore/QStringView>

class QWidget;
struct HistoryMessageMarkupButton;

namespace Ui {
class PopupMenu;
} // namespace Ui

namespace Mod::ButtonCopy {

struct ButtonInfo {
	QString title;
	QString data;
	Logic::ButtonKind kind = Logic::ButtonKind::Other;
	bool rich = false;
	bool valid = false;
};

enum class StringId {
	CopyName,
	CopyCallback,
};

class Provider {
public:
	virtual ~Provider() = default;

	[[nodiscard]] virtual ButtonInfo buttonInfo() const = 0;
};

[[nodiscard]] QString Text(StringId id);
[[nodiscard]] ButtonInfo FromButton(
	const HistoryMessageMarkupButton &button,
	bool rich);
[[nodiscard]] ButtonInfo FromInlineButtonData(QStringView data);
[[nodiscard]] ButtonInfo Resolve(const ClickHandlerPtr &link);
[[nodiscard]] bool IsButtonLink(const ClickHandlerPtr &link);
[[nodiscard]] bool IsRichCallbackButton(const ClickHandlerPtr &link);

bool AddContextActions(Ui::PopupMenu *menu, const ClickHandlerPtr &link);
[[nodiscard]] bool ShowRichCallbackMenu(
	QWidget *parent,
	base::unique_qptr<Ui::PopupMenu> &menu,
	const ClickHandlerPtr &link,
	QPoint globalPos);

} // namespace Mod::ButtonCopy
