/*
This file is part of a custom tdesktop modification.
It is kept outside the official Telegram source tree.
*/
#include "mod/profileid/mod_profile_id_logic.h"

#include <cstdio>
#include <cstdlib>
#include <string>

namespace {

using namespace Mod::ProfileId::Logic;

void Check(bool condition, const char *message) {
	if (!condition) {
		std::fprintf(stderr, "profileid test failed: %s\n", message);
		std::exit(1);
	}
}

} // namespace

int main() {
	Check(ResolveLanguage("ru") == Language::Russian, "ru is Russian");
	Check(ResolveLanguage("ru-RU") == Language::Russian, "ru-RU is Russian");
	Check(ResolveLanguage("ru_RU") == Language::Russian, "ru_RU is Russian");
	Check(ResolveLanguage("RU") == Language::Russian, "RU is Russian");
	Check(ResolveLanguage("en") == Language::English, "en is English");
	Check(ResolveLanguage("uk") == Language::English, "uk falls back to English");
	Check(ResolveLanguage("") == Language::English, "empty falls back to English");

	Check(
		FormatPeerId(PeerType::User, 123456, ApiMode::Telegram) == "123456",
		"telegram user id");
	Check(
		FormatPeerId(PeerType::Chat, 987654, ApiMode::Telegram) == "987654",
		"telegram chat id");
	Check(
		FormatPeerId(PeerType::Channel, 1234567890, ApiMode::Telegram)
			== "1234567890",
		"telegram channel id");

	Check(
		FormatPeerId(PeerType::User, 123456, ApiMode::Bot) == "123456",
		"bot user id");
	Check(
		FormatPeerId(PeerType::Chat, 987654, ApiMode::Bot) == "-987654",
		"bot chat id is negative");
	Check(
		FormatPeerId(PeerType::Channel, 1234567890, ApiMode::Bot)
			== "-1001234567890",
		"bot channel id has -100 prefix");
	Check(
		FormatPeerId(PeerType::Channel, 789, ApiMode::Bot)
			== "-1000000000789",
		"bot channel id uses 10^12 base");
	Check(
		FormatPeerId(PeerType::User, 0, ApiMode::Bot).empty(),
		"zero id is empty");

	const auto both = State{};
	Check(!both.enabled, "default state is disabled");
	Check(both.showTelegram, "default selects Telegram API");
	Check(both.showBot, "default selects Bot API");
	Check(SelectedCount(both) == 2, "default selects both APIs");
	Check(
		DisplayPeerId(both, PeerType::Channel, 42, ApiMode::Telegram).empty(),
		"disabled state hides telegram id");
	Check(
		DisplayPeerId(both, PeerType::Channel, 42, ApiMode::Bot).empty(),
		"disabled state hides bot id");

	const auto telegramOnly = State{
		.enabled = true,
		.showTelegram = true,
		.showBot = false,
	};
	Check(SelectedCount(telegramOnly) == 1, "one API selected");
	Check(
		ShouldShow(telegramOnly, ApiMode::Telegram),
		"telegram-only shows telegram");
	Check(
		!ShouldShow(telegramOnly, ApiMode::Bot),
		"telegram-only hides bot");
	Check(
		DisplayPeerId(telegramOnly, PeerType::Channel, 42, ApiMode::Telegram)
			== "42",
		"telegram-only formats telegram id");
	Check(
		DisplayPeerId(telegramOnly, PeerType::Channel, 42, ApiMode::Bot).empty(),
		"telegram-only formats no bot id");

	const auto botOnly = State{
		.enabled = true,
		.showTelegram = false,
		.showBot = true,
	};
	Check(
		DisplayPeerId(botOnly, PeerType::Channel, 42, ApiMode::Telegram).empty(),
		"bot-only hides telegram id");
	Check(
		DisplayPeerId(botOnly, PeerType::Channel, 42, ApiMode::Bot)
			== "-1000000000042",
		"bot-only formats bot id");

	const auto enabledBoth = State{
		.enabled = true,
		.showTelegram = true,
		.showBot = true,
	};
	Check(SelectedCount(enabledBoth) == 2, "both APIs selected");
	Check(
		DisplayPeerId(enabledBoth, PeerType::User, 42, ApiMode::Telegram)
			== "42",
		"both shows telegram id");
	Check(
		DisplayPeerId(enabledBoth, PeerType::User, 42, ApiMode::Bot) == "42",
		"both shows bot id for user");
	Check(
		DisplayPeerId(enabledBoth, PeerType::Chat, 42, ApiMode::Telegram)
			== "42",
		"both shows positive telegram chat id");
	Check(
		DisplayPeerId(enabledBoth, PeerType::Chat, 42, ApiMode::Bot) == "-42",
		"both shows negative bot chat id");

	const auto none = State{
		.enabled = true,
		.showTelegram = false,
		.showBot = false,
	};
	Check(SelectedCount(none) == 0, "no APIs selected");
	Check(
		DisplayPeerId(none, PeerType::User, 42, ApiMode::Telegram).empty(),
		"none hides telegram id");
	Check(
		DisplayPeerId(none, PeerType::User, 42, ApiMode::Bot).empty(),
		"none hides bot id");

	std::puts("mod_profile_id_logic: all checks passed");
	return 0;
}
