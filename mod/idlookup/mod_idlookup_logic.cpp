/*
This file is part of a custom tdesktop modification.
It is kept outside the official Telegram source tree.
*/
#include "mod/idlookup/mod_idlookup_logic.h"

namespace Mod::IdLookup::Logic {
namespace {

[[nodiscard]] bool IsAsciiDigit(char16_t ch) {
	return ch >= u'0' && ch <= u'9';
}

[[nodiscard]] bool IsWordChar(char16_t ch) {
	return IsAsciiDigit(ch)
		|| (ch >= u'a' && ch <= u'z')
		|| (ch >= u'A' && ch <= u'Z')
		|| ch == u'_';
}

[[nodiscard]] bool IsSpace(char16_t ch) {
	return ch == u' ' || ch == char16_t(0x00A0) || ch == char16_t(0x202F);
}

[[nodiscard]] bool IsPhoneWindowChar(char16_t ch) {
	return IsAsciiDigit(ch)
		|| IsSpace(ch)
		|| ch == u'+'
		|| ch == u'-'
		|| ch == u'('
		|| ch == u')';
}

[[nodiscard]] bool PhoneWindow(
		std::u16string_view text,
		int from,
		int till) {
	auto left = from;
	while (left > 0 && IsPhoneWindowChar(text[left - 1])) {
		--left;
	}
	auto right = till;
	while (right < int(text.size()) && IsPhoneWindowChar(text[right])) {
		++right;
	}
	while (left < right && IsSpace(text[left])) {
		++left;
	}
	while (right > left && IsSpace(text[right - 1])) {
		--right;
	}
	auto digits = 0;
	auto plus = false;
	auto parens = false;
	auto hyphens = 0;
	for (auto i = left; i != right; ++i) {
		const auto ch = text[i];
		if (IsAsciiDigit(ch)) {
			++digits;
		} else if (ch == u'+') {
			plus = true;
		} else if (ch == u'(' || ch == u')') {
			parens = true;
		} else if (ch == u'-') {
			++hyphens;
		}
	}
	if (digits < 7 || digits > 15) {
		return false;
	}
	if (plus || parens) {
		return true;
	}
	return hyphens >= 2 && digits >= 10;
}

[[nodiscard]] std::uint64_t ParseId(
		std::u16string_view text,
		int from,
		int length) {
	auto result = std::uint64_t(0);
	for (auto i = from; i != from + length; ++i) {
		result = result * 10 + std::uint64_t(text[i] - u'0');
	}
	return result;
}

} // namespace

std::vector<IdSpan> FindUserIdSpans(std::u16string_view text) {
	auto result = std::vector<IdSpan>();
	const auto size = int(text.size());
	for (auto i = 0; i < size;) {
		if (!IsAsciiDigit(text[i])) {
			++i;
			continue;
		}
		auto j = i + 1;
		while (j < size && IsAsciiDigit(text[j])) {
			++j;
		}
		const auto length = j - i;
		const auto before = (i > 0) ? text[i - 1] : char16_t(0);
		const auto after = (j < size) ? text[j] : char16_t(0);
		const auto boundaryOk = !IsWordChar(before)
			&& before != u'@'
			&& before != u'+'
			&& !IsWordChar(after)
			&& after != u'@'
			&& after != u'+';
		if (boundaryOk && length >= kMinIdLength && length <= kMaxIdLength) {
			const auto first = text[i];
			auto phone = (first == u'0');
			if (length == kMaxIdLength && (first == u'7' || first == u'8')) {
				phone = true;
			}
			if (!phone && PhoneWindow(text, i, j)) {
				phone = true;
			}
			if (!phone) {
				const auto id = ParseId(text, i, length);
				if (id != 0) {
					result.push_back({ .offset = i, .length = length, .id = id });
				}
			}
		}
		i = j;
	}
	return result;
}

std::string ApiUserUrl(std::string_view baseUrl, std::uint64_t id) {
	auto base = std::string(baseUrl);
	while (!base.empty() && base.back() == '/') {
		base.pop_back();
	}
	if (base.empty()) {
		return {};
	}
	return base + "/user/" + std::to_string(id);
}

bool ResolvedUserMatches(
		std::uint64_t requestedId,
		std::uint64_t resolvedId) {
	return requestedId != 0 && resolvedId == requestedId;
}

} // namespace Mod::IdLookup::Logic
