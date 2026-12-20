/*
This file is part of a custom tdesktop modification.
It is kept outside the official Telegram source tree.
*/
#include "mod/userlookup/mod_user_lookup_logic.h"

#include <iostream>

namespace {

using Mod::UserLookup::Logic::ApiUserUrl;
using Mod::UserLookup::Logic::ResolvedUserMatches;

int Failures = 0;

void Expect(bool condition, const char *message) {
	if (!condition) {
		std::cerr << "FAIL: " << message << '\n';
		++Failures;
	}
}

} // namespace

int main() {
	Expect(
		ApiUserUrl("https://vibegram.tsf.sh/api/v1", 42)
			== "https://vibegram.tsf.sh/api/v1/user/42",
		"api url");
	Expect(
		ApiUserUrl("https://vibegram.tsf.sh/api/v1/", 42)
			== "https://vibegram.tsf.sh/api/v1/user/42",
		"api url trailing slash");
	Expect(
		ApiUserUrl("https://vibegram.tsf.sh/api/v1///", 6919020003ULL)
			== "https://vibegram.tsf.sh/api/v1/user/6919020003",
		"api url many trailing slashes");
	Expect(ApiUserUrl("", 42).empty(), "api url empty base");
	Expect(ResolvedUserMatches(42, 42), "resolved id matches");
	Expect(!ResolvedUserMatches(42, 43), "resolved id mismatch");
	Expect(!ResolvedUserMatches(0, 0), "zero id never matches");
	Expect(!ResolvedUserMatches(0, 42), "zero requested never matches");

	if (Failures) {
		std::cerr << Failures << " failure(s)\n";
		return 1;
	}
	std::cout << "userlookup logic tests passed\n";
	return 0;
}
