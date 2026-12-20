/*
This file is part of a custom tdesktop modification.
It is kept outside the official Telegram source tree.
*/
#include "mod/streamermode/usernamespoiler/mod_username_spoiler_logic.h"

namespace Mod::UsernameSpoiler::Logic {

bool Any(Selection selection) {
	return selection.myUsername || selection.otherUsernames;
}

int Count(Selection selection) {
	return int(selection.myUsername) + int(selection.otherUsernames);
}

bool Selected(Selection selection, Category category) {
	return (category == Category::MyUsername)
		? selection.myUsername
		: selection.otherUsernames;
}

Selection With(Selection selection, Category category, bool value) {
	if (category == Category::MyUsername) {
		selection.myUsername = value;
	} else {
		selection.otherUsernames = value;
	}
	return selection;
}

Selection None() {
	return {};
}

Selection All() {
	return { .myUsername = true, .otherUsernames = true };
}

Selection ToggleMaster(Selection selection) {
	return Any(selection) ? None() : All();
}

} // namespace Mod::UsernameSpoiler::Logic
