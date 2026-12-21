/*
This file is part of a custom tdesktop modification.
It is kept outside the official Telegram source tree.
*/
#include "mod/auth/mod_auth_logic.h"

#include <array>
#include <cstddef>
#include <cstdint>
#include <string>
#include <string_view>

namespace Mod::Auth::Logic {
namespace {

int HexValue(char ch) {
	if (ch >= '0' && ch <= '9') {
		return ch - '0';
	}
	if (ch >= 'a' && ch <= 'f') {
		return ch - 'a' + 10;
	}
	if (ch >= 'A' && ch <= 'F') {
		return ch - 'A' + 10;
	}
	return -1;
}

std::string Decode(std::string_view value) {
	auto result = std::string();
	result.reserve(value.size());
	for (std::size_t i = 0; i < value.size(); ++i) {
		if (value[i] == '%' && i + 2 < value.size()) {
			const auto hi = HexValue(value[i + 1]);
			const auto lo = HexValue(value[i + 2]);
			if (hi >= 0 && lo >= 0) {
				result.push_back(static_cast<char>((hi << 4) | lo));
				i += 2;
				continue;
			}
		}
		result.push_back((value[i] == '+') ? ' ' : value[i]);
	}
	return result;
}

std::string FindParam(std::string_view query, std::string_view key) {
	while (!query.empty()) {
		const auto amp = query.find('&');
		const auto part = query.substr(0, amp);
		const auto eq = part.find('=');
		if (eq != std::string_view::npos && part.substr(0, eq) == key) {
			return Decode(part.substr(eq + 1));
		}
		if (amp == std::string_view::npos) {
			break;
		}
		query.remove_prefix(amp + 1);
	}
	return {};
}

std::string TrimBase(std::string_view baseUrl) {
	auto base = std::string(baseUrl);
	while (!base.empty() && base.back() == '/') {
		base.pop_back();
	}
	return base;
}

} // namespace

std::string AuthEndpoint(std::string_view baseUrl) {
	auto base = TrimBase(baseUrl);
	return base.empty() ? std::string() : base + "/auth/";
}

std::string MiniAppUrl(std::string_view baseUrl) {
	auto base = TrimBase(baseUrl);
	return base.empty() ? std::string() : base + "/auth/miniapp";
}

std::string ExtractInitData(std::string_view url) {
	const auto hash = url.find('#');
	if (hash != std::string_view::npos) {
		const auto value = FindParam(url.substr(hash + 1), "tgWebAppData");
		if (!value.empty()) {
			return value;
		}
	}
	const auto query = url.find('?');
	if (query != std::string_view::npos) {
		const auto end = (hash != std::string_view::npos && hash > query)
			? hash
			: url.size();
		const auto value = FindParam(url.substr(query + 1, end - query - 1), "tgWebAppData");
		if (!value.empty()) {
			return value;
		}
	}
	return FindParam(url, "tgWebAppData");
}

bool Expired(std::int64_t expiresAt, std::int64_t now, std::int64_t skewSeconds) {
	return expiresAt > 0 && now >= expiresAt - skewSeconds;
}

bool ResolvedUserMatches(std::uint64_t requestedId, std::uint64_t resolvedId) {
	return requestedId != 0 && resolvedId == requestedId;
}

int RetryDelayMs(int failureCount) {
	constexpr auto delays = std::array<int, kMaxFailures - 1>{
		3000,
		5000,
		10000,
		30000,
	};
	if (failureCount <= 0 || failureCount >= kMaxFailures) {
		return 0;
	}
	return delays[std::size_t(failureCount - 1)];
}

} // namespace Mod::Auth::Logic
