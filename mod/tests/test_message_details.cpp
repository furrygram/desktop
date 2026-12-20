/*
This file is part of a custom tdesktop modification.
It is kept outside the official Telegram source tree.
*/
#include "mod/messagedetails/mod_message_details_logic.h"

#include <cstdio>
#include <cstdlib>

namespace {

using namespace Mod::MessageDetails::Logic;

void Check(bool condition, const char *message) {
	if (!condition) {
		std::fprintf(stderr, "messagedetails test failed: %s\n", message);
		std::exit(1);
	}
}

} // namespace

int main() {
	Check(ResolveLanguage("ru") == Language::Russian, "ru is Russian");
	Check(ResolveLanguage("ru-RU") == Language::Russian, "ru-RU is Russian");
	Check(ResolveLanguage("en") == Language::English, "en is English");
	Check(ResolveLanguage("uk") == Language::English, "uk falls back to English");

	Check(FormatBytes(0) == "0 B", "zero bytes");
	Check(FormatBytes(1023) == "1023 B", "bytes below kilobyte");
	Check(FormatBytes(1024) == "1.0 KB", "one kilobyte");
	Check(FormatBytes(1536) == "1.5 KB", "one and a half kilobytes");
	Check(FormatBytes(1048576) == "1.0 MB", "one megabyte");
	Check(FormatBytes(1073741824) == "1.0 GB", "one gigabyte");

	Check(FormatDuration(0) == "0:00", "zero duration");
	Check(FormatDuration(5) == "0:05", "seconds duration");
	Check(FormatDuration(65) == "1:05", "minutes duration");
	Check(FormatDuration(3725) == "1:02:05", "hours duration");
	Check(FormatDuration(-3) == "0:00", "negative duration clamps");

	Check(TruncateText("hello", 10) == "hello", "short text unchanged");
	Check(TruncateText("hello world", 8) == "hello...", "long text truncated");
	Check(TruncateText("hello", 0).empty(), "zero limit is empty");

	std::puts("mod_message_details_logic: all checks passed");
	return 0;
}
