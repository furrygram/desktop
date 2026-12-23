#pragma once

#include <string>
#include <string_view>

namespace Mod::LinkCleaner::Logic {

enum class PasteMode { Native, CleanPlain, LinkSelection };
[[nodiscard]] PasteMode ChoosePasteMode(
	bool linkEnabled,
	bool suitableSelection,
	bool plainPaste,
	bool trackingChanged);

// Removes only recognized tracking keys from the raw query of an HTTP(S) URL.
// The caller validates the URL. All remaining characters stay byte-for-byte.
[[nodiscard]] std::string Clean(std::string_view url);

} // namespace Mod::LinkCleaner::Logic
