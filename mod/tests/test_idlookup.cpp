/*
This file is part of a custom tdesktop modification.
It is kept outside the official Telegram source tree.
*/
#include "mod/idlookup/mod_idlookup_logic.h"

#include <iostream>
#include <string_view>
#include <vector>

namespace {

using Mod::IdLookup::Logic::ApiUserUrl;
using Mod::IdLookup::Logic::FindUserIdSpans;
using Mod::IdLookup::Logic::IdSpan;
using Mod::IdLookup::Logic::ResolvedUserMatches;

int Failures = 0;

void Expect(bool condition, const char *message) {
	if (!condition) {
		std::cerr << "FAIL: " << message << '\n';
		++Failures;
	}
}

void ExpectSpans(
		std::u16string_view text,
		std::vector<IdSpan> expected,
		const char *message) {
	const auto actual = FindUserIdSpans(text);
	Expect(actual == expected, message);
}

} // namespace

int main() {
	ExpectSpans(u"id 5876324031 ok", { { 3, 10, 5876324031ULL } }, "10-digit id");
	ExpectSpans(u"id 12345", { { 3, 5, 12345ULL } }, "5-digit id");
	ExpectSpans(u"id 1234", {}, "below min length");
	ExpectSpans(u"id 12345678901", { { 3, 11, 12345678901ULL } }, "11-digit future id");
	ExpectSpans(u"id 123456789012", {}, "12 digits rejected");
	ExpectSpans(u"id5876324031", {}, "adjacent letters before");
	ExpectSpans(u"5876324031abc", {}, "adjacent letters after");
	ExpectSpans(u"5876324031_other", {}, "adjacent underscore after");
	ExpectSpans(u"@5876324031", {}, "mention-like prefix");
	ExpectSpans(u"id 0123456789", {}, "leading zero");
	ExpectSpans(u"id 00000", {}, "zero id");
	ExpectSpans(u"phone +79991234567", {}, "phone with plus");
	ExpectSpans(u"phone +7 999 123-45-67", {}, "formatted phone with plus");
	ExpectSpans(u"phone 8 (999) 123-45-67", {}, "formatted phone with parens");
	ExpectSpans(u"phone 89991234567", {}, "11-digit phone starting with 8");
	ExpectSpans(u"phone 79991234567", {}, "11-digit phone starting with 7");
	ExpectSpans(u"phone 8-999-123-45-67", {}, "formatted phone with hyphens");
	ExpectSpans(u"id-5876324031", { { 3, 10, 5876324031ULL } }, "single hyphen label");
	ExpectSpans(u"5876324031 1234567890", {
		{ 0, 10, 5876324031ULL },
		{ 11, 10, 1234567890ULL },
	}, "two ids separated by space");
	ExpectSpans(u"ID: 1234567890, backup 55555.", {
		{ 4, 10, 1234567890ULL },
		{ 23, 5, 55555ULL },
	}, "two ids in punctuation");
	ExpectSpans(u"date 20.12.2026 and 12345", { { 20, 5, 12345ULL } }, "date ignored, short id allowed");

	Expect(ApiUserUrl("https://vibegram.tsf.sh/api/v1", 42) == "https://vibegram.tsf.sh/api/v1/user/42", "api url");
	Expect(ApiUserUrl("https://vibegram.tsf.sh/api/v1/", 42) == "https://vibegram.tsf.sh/api/v1/user/42", "api url trailing slash");
	Expect(ApiUserUrl("", 42).empty(), "api url empty base");
	Expect(ResolvedUserMatches(42, 42), "resolved id matches");
	Expect(!ResolvedUserMatches(42, 43), "resolved id mismatch");
	Expect(!ResolvedUserMatches(0, 0), "zero id never matches");

	if (Failures) {
		std::cerr << Failures << " failure(s)\n";
		return 1;
	}
	std::cout << "idlookup logic tests passed\n";
	return 0;
}
