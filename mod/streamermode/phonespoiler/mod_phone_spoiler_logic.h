/*
This file is part of a custom tdesktop modification.
It is kept outside the official Telegram source tree.
*/
#pragma once

namespace Mod::PhoneSpoiler::Logic {

enum class Category {
	MyNumber,
	OtherNumbers,
	SharedContacts,
};

struct Selection {
	bool myNumber = false;
	bool otherNumbers = false;
	bool sharedContacts = false;

	friend constexpr bool operator==(Selection, Selection) = default;
};

[[nodiscard]] bool Any(Selection selection);
[[nodiscard]] int Count(Selection selection);
[[nodiscard]] bool Selected(Selection selection, Category category);
[[nodiscard]] Selection With(Selection selection, Category category, bool value);
[[nodiscard]] Selection None();
[[nodiscard]] Selection All();
[[nodiscard]] Selection ToggleMaster(Selection selection);

} // namespace Mod::PhoneSpoiler::Logic
