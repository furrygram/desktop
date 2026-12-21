/*
This file is part of a custom tdesktop modification.
It is kept outside the official Telegram source tree.
*/
#pragma once

#include "base/basic_types.h"

#include <cstdint>

class UserData;

namespace Main {
class Session;
} // namespace Main

namespace Mod::UserLookup {

enum class LookupResult {
	Found,
	NotFound,
	Failed,
	Blocked,
	Timeout,
	AuthError,
	RateLimited,
};

void ResolveUserById(
	Main::Session *session,
	std::uint64_t id,
	Fn<void(LookupResult, UserData *)> done);

} // namespace Mod::UserLookup
