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

	Check(
		DisplayPeerId(State{ .enabled = false, .mode = ApiMode::Bot },
			PeerType::User,
			42).empty(),
		"disabled state hides id");
	Check(
		DisplayPeerId(State{ .enabled = true, .mode = ApiMode::Telegram },
			PeerType::Channel,
			42) == "42",
		"enabled telegram state shows bare id");
	Check(
		DisplayPeerId(State{ .enabled = true, .mode = ApiMode::Bot },
			PeerType::Channel,
			42) == "-1000000000042",
		"enabled bot state shows bot id");
	Check(!State{}.enabled, "default state is disabled");
	Check(State{}.mode == ApiMode::Bot, "default mode is Bot API");

	std::puts("mod_profile_id_logic: all checks passed");
	return 0;
}
