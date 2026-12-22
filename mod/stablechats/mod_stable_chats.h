#pragma once

#include "base/timer.h"

class QWidget;
namespace Dialogs { class IndexedList; }

namespace Mod::StableChats {

[[nodiscard]] bool Enabled();
void SetEnabled(bool enabled);

// Continue the native temporary freeze only while the real list is hovered.
[[nodiscard]] bool ExtendFreeze(
	QWidget *widget,
	Dialogs::IndexedList *list,
	base::Timer &timer,
	bool normalList,
	bool dragging,
	crl::time timeout);

} // namespace Mod::StableChats
