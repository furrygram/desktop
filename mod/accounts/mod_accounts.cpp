/*
This file is part of a custom tdesktop modification.
It is kept outside the official Telegram source tree.
*/
#include "mod/accounts/mod_accounts.h"

#include <limits>

namespace Mod::Accounts {
namespace {

constexpr auto kUiSafeLimit = std::numeric_limits<int>::max() - 2;

} // namespace

int EffectiveLimit(int) noexcept {
	return kUiSafeLimit;
}

bool CanAdd(int count) noexcept {
	return (count >= 0) && (count < kUiSafeLimit);
}

bool CanAdd(std::size_t count) noexcept {
	return count < static_cast<std::size_t>(kUiSafeLimit);
}

bool ValidStoredCount(int count) noexcept {
	return (count > 0) && (count <= kUiSafeLimit);
}

bool ValidStoredIndex(int index) noexcept {
	return (index >= 0) && (index < kUiSafeLimit);
}

bool ShowPremiumAccountLimit() noexcept {
	return false;
}

} // namespace Mod::Accounts
