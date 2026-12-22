#include "mod/stablechats/mod_stable_chats_logic.h"

namespace Mod::StableChats::Logic {

bool ShouldHold(HoverState state) {
	return state.enabled
		&& state.visible
		&& state.activeWindow
		&& state.pointerOverList
		&& state.normalList
		&& !state.dragging;
}

} // namespace Mod::StableChats::Logic
