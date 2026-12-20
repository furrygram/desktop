/*
This file is part of a custom tdesktop modification.
It is kept outside the official Telegram source tree.
*/
#include "mod/userlookup/mod_user_lookup_logic.h"

namespace Mod::UserLookup::Logic {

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

} // namespace Mod::UserLookup::Logic
