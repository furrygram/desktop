/*
This file is part of a custom tdesktop modification.
It is kept outside the official Telegram source tree.
*/
#pragma once

#include <string_view>
#include <vector>

namespace Mod::ButtonCopy::Logic {

enum class Language {
	English,
	Russian,
};

enum class ButtonKind {
	Other,
	Callback,
	Url,
	Auth,
	WebView,
	SimpleWebView,
	CopyText,
};

enum class MenuAction {
	CopyName,
	CopyCallback,
	CopyLink,
	CopyStock,
};

[[nodiscard]] Language ResolveLanguage(std::string_view languageId);
[[nodiscard]] bool IsCallback(ButtonKind kind);
[[nodiscard]] bool HasCopyableLink(ButtonKind kind);
[[nodiscard]] bool IsRichCallbackMenu(bool rich, ButtonKind kind);
[[nodiscard]] std::vector<MenuAction> MenuActionsFor(
	ButtonKind kind,
	bool hasData,
	bool hasStockCopy);

} // namespace Mod::ButtonCopy::Logic
