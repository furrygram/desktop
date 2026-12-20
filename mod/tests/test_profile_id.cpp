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

	const auto defaults = State{};
	Check(!defaults.enabled, "default state is disabled");
	Check(defaults.mode == Mode::Both, "default mode is Both");
	Check(!defaults.spoiler, "default spoiler is off");

	Check(ShowsApi(Mode::Telegram, ApiMode::Telegram), "Telegram mode shows TG");
	Check(!ShowsApi(Mode::Telegram, ApiMode::Bot), "Telegram mode hides Bot");
	Check(!ShowsApi(Mode::Bot, ApiMode::Telegram), "Bot mode hides TG");
	Check(ShowsApi(Mode::Bot, ApiMode::Bot), "Bot mode shows Bot");
	Check(ShowsApi(Mode::Both, ApiMode::Telegram), "Both shows TG");
	Check(ShowsApi(Mode::Both, ApiMode::Bot), "Both shows Bot");

	const auto disabled = State{
		.enabled = false,
		.mode = Mode::Both,
	};
	Check(
		DisplayPeerId(disabled, PeerType::Channel, 42, ApiMode::Telegram).empty(),
		"disabled hides telegram id");
	Check(
		DisplayPeerId(disabled, PeerType::Channel, 42, ApiMode::Bot).empty(),
		"disabled hides bot id");

	const auto telegramOnly = State{
		.enabled = true,
		.mode = Mode::Telegram,
	};
	Check(
		DisplayPeerId(telegramOnly, PeerType::Channel, 42, ApiMode::Telegram)
			== "42",
		"telegram-only formats telegram id");
	Check(
		DisplayPeerId(telegramOnly, PeerType::Channel, 42, ApiMode::Bot).empty(),
		"telegram-only hides bot id");

	const auto botOnly = State{
		.enabled = true,
		.mode = Mode::Bot,
	};
	Check(
		DisplayPeerId(botOnly, PeerType::Channel, 42, ApiMode::Telegram).empty(),
		"bot-only hides telegram id");
	Check(
		DisplayPeerId(botOnly, PeerType::Channel, 42, ApiMode::Bot)
			== "-1000000000042",
		"bot-only formats bot id");

	const auto both = State{
		.enabled = true,
		.mode = Mode::Both,
	};
	Check(
		DisplayPeerId(both, PeerType::User, 42, ApiMode::Telegram) == "42",
		"Both shows telegram id");
	Check(
		DisplayPeerId(both, PeerType::User, 42, ApiMode::Bot) == "42",
		"Both shows bot id for user");
	Check(
		DisplayPeerId(both, PeerType::Chat, 42, ApiMode::Telegram) == "42",
		"Both shows positive telegram chat id");
	Check(
		DisplayPeerId(both, PeerType::Chat, 42, ApiMode::Bot) == "-42",
		"Both shows negative bot chat id");

	const auto spoiled = State{
		.enabled = true,
		.mode = Mode::Both,
		.spoiler = true,
	};
	Check(spoiled.spoiler, "spoiler flag can be enabled");
	Check(
		DisplayPeerId(spoiled, PeerType::User, 42, ApiMode::Telegram) == "42",
		"spoiler does not change telegram id text");
	Check(
		DisplayPeerId(spoiled, PeerType::User, 42, ApiMode::Bot) == "42",
		"spoiler does not change bot id text");

	std::puts("mod_profile_id_logic: all checks passed");
	return 0;
}
