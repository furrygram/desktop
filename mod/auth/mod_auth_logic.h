/*
This file is part of a custom tdesktop modification.
It is kept outside the official Telegram source tree.
*/
#pragma once

#include <cstdint>
#include <string>
#include <string_view>

namespace Mod::Auth::Logic {

constexpr auto kMaxFailures = 5;

[[nodiscard]] std::string AuthEndpoint(std::string_view baseUrl);
[[nodiscard]] std::string MiniAppUrl(std::string_view baseUrl);
[[nodiscard]] std::string ExtractInitData(std::string_view url);
[[nodiscard]] bool Expired(std::int64_t expiresAt, std::int64_t now, std::int64_t skewSeconds = 60);
[[nodiscard]] bool ResolvedUserMatches(
	std::uint64_t requestedId,
	std::uint64_t resolvedId);
[[nodiscard]] int RetryDelayMs(int failureCount);

} // namespace Mod::Auth::Logic
