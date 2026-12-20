/*
This file is part of a custom tdesktop modification.
It is kept outside the official Telegram source tree.
*/
#include "mod/buttoncopy/mod_button_copy_logic.h"

#include <cstdio>
#include <cstdlib>
#include <vector>

namespace {

using namespace Mod::ButtonCopy::Logic;

void Check(bool condition, const char *message) {
	if (!condition) {
		std::fprintf(stderr, "buttoncopy test failed: %s\n", message);
		std::exit(1);
	}
}

void CheckActions(
		ButtonKind kind,
		bool hasData,
		bool hasStockCopy,
		std::vector<MenuAction> expected,
		const char *message) {
	Check(MenuActionsFor(kind, hasData, hasStockCopy) == expected, message);
}

} // namespace

int main() {
	Check(ResolveLanguage("ru") == Language::Russian, "ru is Russian");
	Check(ResolveLanguage("ru-RU") == Language::Russian, "ru-RU is Russian");
	Check(ResolveLanguage("ru_RU") == Language::Russian, "ru_RU is Russian");
	Check(ResolveLanguage("RU") == Language::Russian, "RU is Russian");
	Check(ResolveLanguage("en") == Language::English, "en is English");
	Check(ResolveLanguage("en-US") == Language::English, "en-US is English");
	Check(ResolveLanguage("uk") == Language::English, "uk falls back to English");
	Check(ResolveLanguage("de") == Language::English, "de falls back to English");
	Check(ResolveLanguage("") == Language::English, "empty falls back to English");

	Check(IsCallback(ButtonKind::Callback), "callback kind is callback");
	Check(!IsCallback(ButtonKind::Url), "url kind is not callback");
	Check(IsCallback(ButtonKind::Other) == false, "other kind is not callback");
	Check(HasCopyableLink(ButtonKind::Url), "url has copyable link");
	Check(HasCopyableLink(ButtonKind::Auth), "auth has copyable link");
	Check(HasCopyableLink(ButtonKind::WebView), "webview has copyable link");
	Check(HasCopyableLink(ButtonKind::SimpleWebView), "simple webview has copyable link");
	Check(!HasCopyableLink(ButtonKind::Callback), "callback has no copyable link");
	Check(!HasCopyableLink(ButtonKind::CopyText), "copy text has no copyable link");

	Check(IsRichCallbackMenu(true, ButtonKind::Callback), "rich callback custom menu");
	Check(!IsRichCallbackMenu(false, ButtonKind::Callback), "regular callback uses message menu");
	Check(!IsRichCallbackMenu(true, ButtonKind::Url), "rich url does not use callback menu");
	Check(!IsRichCallbackMenu(true, ButtonKind::Other), "rich other button uses message menu");

	CheckActions(
		ButtonKind::Callback, true, false,
		{ MenuAction::CopyName, MenuAction::CopyCallback },
		"callback menu has name then callback");
	CheckActions(
		ButtonKind::Callback, false, false,
		{ MenuAction::CopyName, MenuAction::CopyCallback },
		"callback menu always has callback action");
	CheckActions(
		ButtonKind::Url, true, false,
		{ MenuAction::CopyName, MenuAction::CopyLink },
		"url menu has name above link");
	CheckActions(
		ButtonKind::WebView, true, false,
		{ MenuAction::CopyName, MenuAction::CopyLink },
		"webview menu has name and link");
	CheckActions(
		ButtonKind::SimpleWebView, true, false,
		{ MenuAction::CopyName, MenuAction::CopyLink },
		"simple webview menu has name and link");
	CheckActions(
		ButtonKind::Url, false, false,
		{ MenuAction::CopyName },
		"url without data still has copy name");
	CheckActions(
		ButtonKind::CopyText, true, true,
		{ MenuAction::CopyName, MenuAction::CopyStock },
		"copy text keeps stock copy action");
	CheckActions(
		ButtonKind::Other, true, false,
		{ MenuAction::CopyName },
		"all buttons have copy name");
	CheckActions(
		ButtonKind::Other, true, true,
		{ MenuAction::CopyName, MenuAction::CopyStock },
		"stock copy action follows copy name");

	std::puts("mod_button_copy_logic: all checks passed");
	return 0;
}
