#include "mod/stablechats/mod_stable_chats_logic.h"

#include <cstdlib>
#include <iostream>

using Mod::StableChats::Logic::HoverState;
using Mod::StableChats::Logic::ShouldHold;

int main() {
	const auto check = [](bool condition, const char *description) {
		if (!condition) {
			std::cerr << "Stable chats: " << description << '\n';
			std::exit(1);
		}
	};
	const auto hovered = HoverState{ true, true, true, true, true, false };
	check(ShouldHold(hovered), "active hover extends freeze");
	auto state = hovered;
	state.enabled = false;
	check(!ShouldHold(state), "disabled preserves native timer");
	state = hovered;
	state.visible = false;
	check(!ShouldHold(state), "hidden list releases");
	state = hovered;
	state.activeWindow = false;
	check(!ShouldHold(state), "background window releases");
	state = hovered;
	state.pointerOverList = false;
	check(!ShouldHold(state), "pointer leave releases");
	state = hovered;
	state.normalList = false;
	check(!ShouldHold(state), "search results unaffected");
	state = hovered;
	state.dragging = true;
	check(!ShouldHold(state), "manual reorder/drag unaffected");
}
