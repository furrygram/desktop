#pragma once

namespace Mod::StableChats::Logic {

struct HoverState {
	bool enabled = false;
	bool visible = false;
	bool activeWindow = false;
	bool pointerOverList = false;
	bool normalList = false;
	bool dragging = false;
};

[[nodiscard]] bool ShouldHold(HoverState state);

} // namespace Mod::StableChats::Logic
