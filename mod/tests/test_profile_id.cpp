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
	Check(!defaults.spoiler, "default spoiler is off");

	const auto disabled = State{ .enabled = false };
	Check(
		DisplayPeerId(disabled, PeerType::Channel, 42, ApiMode::Telegram).empty(),
		"disabled hides telegram id");
	Check(
		DisplayPeerId(disabled, PeerType::Channel, 42, ApiMode::Bot).empty(),
		"disabled hides bot id");

	const auto enabled = State{ .enabled = true };
	Check(
		DisplayPeerId(enabled, PeerType::Channel, 42, ApiMode::Telegram) == "42",
		"enabled shows telegram id");
	Check(
		DisplayPeerId(enabled, PeerType::Channel, 42, ApiMode::Bot)
			== "-1000000000042",
		"enabled shows bot id");
	Check(
		DisplayPeerId(enabled, PeerType::Chat, 42, ApiMode::Telegram) == "42",
		"enabled shows positive telegram chat id");
	Check(
		DisplayPeerId(enabled, PeerType::Chat, 42, ApiMode::Bot) == "-42",
		"enabled shows negative bot chat id");
	Check(
		DisplayPeerId(enabled, PeerType::User, 42, ApiMode::Telegram) == "42",
		"enabled shows telegram user id");
	Check(
		DisplayPeerId(enabled, PeerType::User, 42, ApiMode::Bot) == "42",
		"enabled shows bot user id");

	const auto spoiled = State{ .enabled = true, .spoiler = true };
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
