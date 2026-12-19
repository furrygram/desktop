/*
This file is part of a custom tdesktop modification.
It is kept outside the official Telegram source tree.
*/
#pragma once

#include <cstddef>

namespace Mod::Accounts {

[[nodiscard]] int EffectiveLimit(int premiumAccounts) noexcept;

[[nodiscard]] bool CanAdd(int count) noexcept;
[[nodiscard]] bool CanAdd(std::size_t count) noexcept;

[[nodiscard]] bool ValidStoredCount(int count) noexcept;
[[nodiscard]] bool ValidStoredIndex(int index) noexcept;

[[nodiscard]] bool ShowPremiumAccountLimit() noexcept;

} // namespace Mod::Accounts
