#include "mod/stablechats/mod_stable_chats.h"

#include "mod/stablechats/mod_stable_chats_logic.h"
#include "mod/storage/mod_storage_qt.h"
#include "dialogs/dialogs_indexed_list.h"

#include <QtGui/QCursor>
#include <QtWidgets/QWidget>

namespace Mod::StableChats {
namespace {

bool &Setting() {
	static auto enabled = Storage::ConfigBool(u"dialogs.stable_on_hover"_q, false);
	return enabled;
}

} // namespace

bool Enabled() {
	return Setting();
}

void SetEnabled(bool enabled) {
	Setting() = enabled;
	(void)Storage::ConfigSet(u"dialogs.stable_on_hover"_q, enabled);
}

bool ExtendFreeze(
		QWidget *widget,
		Dialogs::IndexedList *list,
		base::Timer &timer,
		bool normalList,
		bool dragging,
		crl::time timeout) {
	if (!Logic::ShouldHold({
		.enabled = Enabled(),
		.visible = widget->isVisible(),
		.activeWindow = widget->isActiveWindow(),
		.pointerOverList = widget->underMouse()
			&& widget->rect().contains(widget->mapFromGlobal(QCursor::pos())),
		.normalList = normalList,
		.dragging = dragging,
	})) {
		return false;
	}
	list->freeze();
	timer.callOnce(timeout);
	return true;
}

} // namespace Mod::StableChats
