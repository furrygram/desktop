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
	Check(defaults.mode == Mode::Hidden, "default mode is hidden");
	Check(!defaults.spoiler, "default spoiler is off");

	const auto hidden = State{ .mode = Mode::Hidden };
	Check(
		DisplayPeerId(hidden, PeerType::Channel, 42).empty(),
		"hidden mode hides channel id");
	Check(
		DisplayPeerId(hidden, PeerType::Chat, 42).empty(),
		"hidden mode hides chat id");
	Check(
		DisplayPeerId(hidden, PeerType::User, 42).empty(),
		"hidden mode hides user id");

	const auto telegram = State{ .mode = Mode::Telegram };
	Check(
		DisplayPeerId(telegram, PeerType::Channel, 42) == "42",
		"telegram mode shows positive channel id");
	Check(
		DisplayPeerId(telegram, PeerType::Chat, 42) == "42",
		"telegram mode shows positive chat id");
	Check(
		DisplayPeerId(telegram, PeerType::User, 42) == "42",
		"telegram mode shows positive user id");
	Check(
		DisplayPeerId(telegram, PeerType::Channel, 0).empty(),
		"telegram mode hides zero id");

	const auto bot = State{ .mode = Mode::BotApi };
	Check(
		DisplayPeerId(bot, PeerType::User, 42) == "42",
		"bot mode keeps user id positive");
	Check(
		DisplayPeerId(bot, PeerType::Chat, 42) == "-42",
		"bot mode prefixes private chat id with minus");
	Check(
		DisplayPeerId(bot, PeerType::Channel, 42) == "-1000000000042",
		"bot mode prefixes channel id with -100");

	const auto spoiled = State{ .mode = Mode::BotApi, .spoiler = true };
	Check(spoiled.spoiler, "spoiler flag can be enabled");
	Check(
		DisplayPeerId(spoiled, PeerType::Channel, 42) == "-1000000000042",
		"spoiler does not change bot id text");

	std::puts("mod_profile_id_logic: all checks passed");
	return 0;
}
