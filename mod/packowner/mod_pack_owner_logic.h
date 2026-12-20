/*
This file is part of a custom tdesktop modification.
It is kept outside the official Telegram source tree.
*/
#pragma once

#include <cstdint>

namespace Mod::PackOwner::Logic {

[[nodiscard]] std::uint64_t OwnerIdFromPackId(std::uint64_t packId);

} // namespace Mod::PackOwner::Logic
