/*
This file is part of a custom tdesktop modification.
It is kept outside the official Telegram source tree.
*/
#include "mod/buttoncopy/mod_button_copy_logic.h"

#include <cctype>
#include <string>

namespace Mod::ButtonCopy::Logic {

Language ResolveLanguage(std::string_view languageId) {
	auto normalized = std::string();
	normalized.reserve(languageId.size());
	for (const auto ch : languageId) {
		normalized.push_back(static_cast<char>(
			std::tolower(static_cast<unsigned char>(ch))));
	}
	if (normalized == "ru"
		|| normalized.starts_with("ru-")
		|| normalized.starts_with("ru_")) {
		return Language::Russian;
	}
	return Language::English;
}

bool IsCallback(ButtonKind kind) {
	return kind == ButtonKind::Callback;
}

bool HasCopyableLink(ButtonKind kind) {
	switch (kind) {
	case ButtonKind::Url:
	case ButtonKind::Auth:
	case ButtonKind::WebView:
	case ButtonKind::SimpleWebView:
		return true;
	default:
		return false;
	}
}

bool IsRichCallbackMenu(bool rich, ButtonKind kind) {
	return rich && IsCallback(kind);
}

std::vector<MenuAction> MenuActionsFor(
		ButtonKind kind,
		bool hasData,
		bool hasStockCopy) {
	auto result = std::vector<MenuAction>();
	result.push_back(MenuAction::CopyName);
	if (IsCallback(kind)) {
		result.push_back(MenuAction::CopyCallback);
	} else if (HasCopyableLink(kind)) {
		if (hasData) {
			result.push_back(MenuAction::CopyLink);
		}
	} else if (hasStockCopy) {
		result.push_back(MenuAction::CopyStock);
	}
	return result;
}

} // namespace Mod::ButtonCopy::Logic
