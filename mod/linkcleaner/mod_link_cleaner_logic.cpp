#include "mod/linkcleaner/mod_link_cleaner_logic.h"

#include <algorithm>
#include <array>
#include <vector>

namespace Mod::LinkCleaner::Logic {
namespace {

std::string Lower(std::string_view text) {
	auto result = std::string(text);
	for (auto &ch : result) {
		if (ch >= 'A' && ch <= 'Z') ch += 'a' - 'A';
	}
	return result;
}

bool Tracking(std::string_view key) {
	constexpr auto keys = std::array<std::string_view, 20>{
		"utm_source", "utm_medium", "utm_campaign", "utm_term",
		"utm_content", "utm_id", "utm_source_platform", "utm_creative_format",
		"utm_marketing_tactic", "gclid", "dclid", "gbraid", "wbraid",
		"fbclid", "msclkid", "ttclid", "twclid", "yclid", "mc_cid", "mc_eid",
	};
	return std::find(keys.begin(), keys.end(), key) != keys.end();
}

bool Sensitive(std::string_view key) {
	constexpr auto keys = std::array<std::string_view, 14>{
		"sig", "signature", "token", "access_token", "auth", "auth_token",
		"code", "state", "key", "expires", "policy", "key-pair-id",
		"hmac", "hash",
	};
	return key.starts_with("x-amz-") || key.starts_with("x-goog-")
		|| key.find('%') != key.npos
		|| std::find(keys.begin(), keys.end(), key) != keys.end();
}

} // namespace

PasteMode ChoosePasteMode(
		bool linkEnabled,
		bool suitableSelection,
		bool plainPaste,
		bool trackingChanged) {
	return (linkEnabled && suitableSelection && !plainPaste)
		? PasteMode::LinkSelection
		: trackingChanged
		? PasteMode::CleanPlain
		: PasteMode::Native;
}

std::string Clean(std::string_view url) {
	const auto unchanged = [&] { return std::string(url); };
	const auto scheme = url.find("://");
	if (scheme == url.npos) return unchanged();
	const auto protocol = Lower(url.substr(0, scheme));
	if (protocol != "http" && protocol != "https") return unchanged();
	const auto query = url.find('?', scheme + 3);
	const auto fragment = url.find('#', scheme + 3);
	if (query == url.npos || (fragment != url.npos && fragment < query)) {
		return unchanged();
	}
	const auto end = fragment == url.npos ? url.size() : fragment;
	const auto raw = url.substr(query + 1, end - query - 1);
	// Ambiguous legacy semicolon separators are deliberately unsupported.
	if (raw.find(';') != raw.npos) return unchanged();
	auto kept = std::vector<std::string_view>();
	auto removed = false;
	for (auto start = size_t(0); start <= raw.size();) {
		const auto amp = raw.find('&', start);
		const auto part = raw.substr(start, amp == raw.npos ? raw.npos : amp - start);
		const auto equals = part.find('=');
		const auto key = Lower(part.substr(0, equals));
		if (Sensitive(key)) return unchanged();
		if (Tracking(key) && equals != part.npos) {
			removed = true;
		} else {
			kept.push_back(part);
		}
		if (amp == raw.npos) break;
		start = amp + 1;
	}
	if (!removed) return unchanged();
	auto result = std::string(url.substr(0, query));
	if (!kept.empty()) {
		result += '?';
		for (auto i = size_t(0); i < kept.size(); ++i) {
			if (i) result += '&';
			result += kept[i];
		}
	}
	result += url.substr(end);
	return result;
}

} // namespace Mod::LinkCleaner::Logic
