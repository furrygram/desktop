/*
This file is part of a custom tdesktop modification.
It is kept outside the official Telegram source tree.
*/
#include "mod/streamermode/usernamespoiler/mod_username_spoiler_logic.h"

#include <cstdio>
#include <cstdlib>

namespace {

using namespace Mod::UsernameSpoiler::Logic;

void Check(bool condition, const char *message) {
	if (!condition) {
		std::fprintf(stderr, "usernamespoiler test failed: %s\n", message);
		std::exit(1);
	}
}

} // namespace

int main() {
	Check(!Any(None()), "empty selection is inactive");
	Check(Count(None()) == 0, "empty count");
	Check(Count(All()) == 2, "all count");
	Check(Any(All()), "all is active");

	auto selection = None();
	selection = With(selection, Category::MyUsername, true);
	Check(Selected(selection, Category::MyUsername), "my username selected");
	Check(!Selected(selection, Category::OtherUsernames), "others not selected");
	Check(Count(selection) == 1, "single count");

	selection = With(selection, Category::OtherUsernames, true);
	Check(Count(selection) == 2, "both selected");

	selection = With(selection, Category::MyUsername, false);
	Check(Count(selection) == 1, "one cleared");
	Check(Selected(selection, Category::OtherUsernames), "other remains");

	Check(ToggleMaster(selection) == None(), "master clears partial");
	Check(ToggleMaster(None()) == All(), "master selects all");

	std::puts("mod_usernamespoiler_logic: all checks passed");
	return 0;
}
