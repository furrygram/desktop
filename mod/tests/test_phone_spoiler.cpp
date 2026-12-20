/*
This file is part of a custom tdesktop modification.
It is kept outside the official Telegram source tree.
*/
#include "mod/streamermode/phonespoiler/mod_phone_spoiler_logic.h"

#include <cstdio>
#include <cstdlib>

namespace {

using namespace Mod::PhoneSpoiler::Logic;

void Check(bool condition, const char *message) {
	if (!condition) {
		std::fprintf(stderr, "phonespoiler test failed: %s\n", message);
		std::exit(1);
	}
}

} // namespace

int main() {
	Check(!Any(None()), "empty selection is not active");
	Check(Count(None()) == 0, "empty selection count");
	Check(Count(All()) == 3, "all selection count");
	Check(Any(All()), "all selection is active");

	auto selection = None();
	selection = With(selection, Category::MyNumber, true);
	Check(Selected(selection, Category::MyNumber), "my number selected");
	Check(!Selected(selection, Category::OtherNumbers), "others not selected");
	Check(Count(selection) == 1, "single selection count");

	selection = With(selection, Category::SharedContacts, true);
	Check(Count(selection) == 2, "shared contacts counted separately");
	Check(Any(selection), "partial selection active");

	selection = With(selection, Category::MyNumber, false);
	Check(Count(selection) == 1, "unsetting one category");
	Check(Selected(selection, Category::SharedContacts), "shared remains");
	Check(!Selected(selection, Category::MyNumber), "my number cleared");

	Check(Count(ToggleMaster(None())) == 3, "master on selects all");
	Check(Count(ToggleMaster(selection)) == 0, "master off clears partial");
	Check(Count(ToggleMaster(All())) == 0, "master off clears all");
	Check(ToggleMaster(All()) == None(), "master off result");

	std::puts("mod_phonespoiler_logic: all checks passed");
	return 0;
}
