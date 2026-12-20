/*
This file is part of a custom tdesktop modification.
It is kept outside the official Telegram source tree.
*/
#include "mod/packowner/mod_pack_owner_logic.h"

namespace Mod::PackOwner::Logic {

std::uint64_t OwnerIdFromPackId(std::uint64_t packId) {
	auto ownerId = packId >> 32;
	if (((packId >> 16) & 0xff) == 0x3f) {
		ownerId |= 0x80000000ULL;
	}
	if ((packId >> 24) & 0xff) {
		ownerId += 0x100000000ULL;
	}
	return ownerId;
}

} // namespace Mod::PackOwner::Logic
