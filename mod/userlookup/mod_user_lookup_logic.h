/*
This file is part of a custom tdesktop modification.
It is kept outside the official Telegram source tree.
*/
#pragma once

#include <cstdint>
#include <string>
#include <string_view>

namespace Mod::UserLookup::Logic {

[[nodiscard]] std::string ApiUserUrl(
	std::string_view baseUrl,
	std::uint64_t id);
[[nodiscard]] bool ResolvedUserMatches(
	std::uint64_t requestedId,
	std::uint64_t resolvedId);

} // namespace Mod::UserLookup::Logic
