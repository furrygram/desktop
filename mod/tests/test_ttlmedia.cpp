/*
This file is part of a custom tdesktop modification.
It is kept outside the official Telegram source tree.
*/
#include "mod/ttlmedia/mod_ttlmedia_logic.h"

#include <cstdio>
#include <cstdlib>

namespace {

using namespace Mod::TtlMedia::Logic;

void Check(bool condition, const char *message) {
	if (!condition) {
		std::fprintf(stderr, "ttlmedia test failed: %s\n", message);
		std::exit(1);
	}
}

} // namespace

int main() {
	Check(ResolveLanguage("ru") == Language::Russian, "ru is Russian");
	Check(ResolveLanguage("ru-RU") == Language::Russian, "ru-RU is Russian");
	Check(ResolveLanguage("ru_RU") == Language::Russian, "ru_RU is Russian");
	Check(ResolveLanguage("RU") == Language::Russian, "RU is Russian");
	Check(ResolveLanguage("en") == Language::English, "en is English");
	Check(ResolveLanguage("en-US") == Language::English, "en-US is English");
	Check(ResolveLanguage("uk") == Language::English, "uk falls back to English");
	Check(ResolveLanguage("de") == Language::English, "de falls back to English");
	Check(ResolveLanguage("") == Language::English, "empty falls back to English");

	Check(KeepUnreadOnMarkRead(true, true), "incoming TTL media stays unread");
	Check(!KeepUnreadOnMarkRead(false, true), "outgoing TTL media marks read");
	Check(!KeepUnreadOnMarkRead(true, false), "regular media marks read");
	Check(!KeepUnreadOnMarkRead(false, false), "non-media does not stay unread");

	Check(CanBurn(true, true, false, true), "incoming unread TTL media can burn");
	Check(!CanBurn(false, true, false, true), "missing media cannot burn");
	Check(!CanBurn(true, false, false, true), "non-TTL media cannot burn");
	Check(!CanBurn(true, true, true, true), "outgoing media cannot burn");
	Check(!CanBurn(true, true, false, false), "read media cannot burn");

	std::puts("mod_ttlmedia_logic: all checks passed");
	return 0;
}
