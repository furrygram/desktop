/*
This file is part of a custom tdesktop modification.
It is kept outside the official Telegram source tree.
*/
#pragma once

namespace Mod::UsernameSpoiler::Logic {

enum class Category {
	MyUsername,
	OtherUsernames,
};

struct Selection {
	bool myUsername = false;
	bool otherUsernames = false;

	friend constexpr bool operator==(Selection, Selection) = default;
};

[[nodiscard]] bool Any(Selection selection);
[[nodiscard]] int Count(Selection selection);
[[nodiscard]] bool Selected(Selection selection, Category category);
[[nodiscard]] Selection With(Selection selection, Category category, bool value);
[[nodiscard]] Selection None();
[[nodiscard]] Selection All();
[[nodiscard]] Selection ToggleMaster(Selection selection);

} // namespace Mod::UsernameSpoiler::Logic
