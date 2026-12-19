/*
This file is part of a custom tdesktop modification.
It is kept outside the official Telegram source tree.
*/
#include "mod/accounts/mod_accounts.h"

#include <cstddef>
#include <iostream>
#include <limits>

namespace {

int Failures = 0;

void Check(bool condition, const char *expression) {
	if (!condition) {
		std::cerr << "FAIL: " << expression << '\n';
		++Failures;
	}
}

} // namespace

#define CHECK(expression) Check((expression), #expression)

int main() {
	using namespace Mod::Accounts;

	const auto limit = EffectiveLimit(0);
	CHECK(limit > 6);
	CHECK(limit < std::numeric_limits<int>::max());
	CHECK(EffectiveLimit(1) == limit);
	CHECK(EffectiveLimit(3) == limit);
	CHECK(EffectiveLimit(100) == limit);

	CHECK(CanAdd(0));
	CHECK(CanAdd(2));
	CHECK(CanAdd(3));
	CHECK(CanAdd(6));
	CHECK(CanAdd(7));
	CHECK(CanAdd(1000));
	CHECK(CanAdd(limit - 1));
	CHECK(!CanAdd(-1));
	CHECK(!CanAdd(limit));
	CHECK(CanAdd(std::size_t(7)));
	CHECK(!CanAdd(std::size_t(limit)));

	CHECK(!ValidStoredCount(-1));
	CHECK(!ValidStoredCount(0));
	CHECK(ValidStoredCount(1));
	CHECK(ValidStoredCount(4));
	CHECK(ValidStoredCount(7));
	CHECK(ValidStoredCount(limit));
	CHECK(!ValidStoredCount(limit + 1));

	CHECK(!ValidStoredIndex(-1));
	CHECK(ValidStoredIndex(0));
	CHECK(ValidStoredIndex(5));
	CHECK(ValidStoredIndex(6));
	CHECK(ValidStoredIndex(7));
	CHECK(ValidStoredIndex(limit - 1));
	CHECK(!ValidStoredIndex(limit));

	CHECK(!ShowPremiumAccountLimit());

	if (Failures) {
		return 1;
	}
	std::cout << "mod_accounts: all checks passed\n";
	return 0;
}
