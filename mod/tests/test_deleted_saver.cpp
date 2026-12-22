/*
This file is part of a custom tdesktop modification.
It is kept outside the official Telegram source tree.
*/
#include "mod/deletedsaver/mod_deleted_saver_logic.h"

#include <iostream>
#include <string>
#include <vector>

namespace {

using namespace Mod::DeletedSaver::Logic;
using MediaKind = Mod::MessageHistory::Logic::MediaKind;

int Failures = 0;

void Check(bool condition, const char *expression) {
	if (!condition) {
		std::cerr << "FAIL: " << expression << '\n';
		++Failures;
	}
}

PeerKey Key(std::uint64_t account, std::uint64_t peer) {
	return PeerKey{ account, peer };
}

} // namespace

#define CHECK(expression) Check((expression), #expression)

int main() {
	{
		const auto rules = DefaultRules();
		for (const auto source : { Source::Private, Source::Bots, Source::Groups, Source::Channels }) {
			const auto &rule = RuleFor(rules, source);
			CHECK(rule.enabled);
			CHECK(rule.mode == SourceMode::All);
			for (const auto type : { FileType::Photos, FileType::Videos, FileType::Voice, FileType::Gif, FileType::Files, FileType::Audio, FileType::Stickers }) {
				CHECK(rule.types[static_cast<std::size_t>(type)]);
				CHECK(ShouldSave(rules, source, Key(42, 1001), type));
			}
		}
	}

	{
		CHECK(FileTypeFor(MediaKind::Photo) == FileType::Photos);
		CHECK(FileTypeFor(MediaKind::Video) == FileType::Videos);
		CHECK(FileTypeFor(MediaKind::Voice) == FileType::Voice);
		CHECK(FileTypeFor(MediaKind::VideoMessage) == FileType::Voice);
		CHECK(FileTypeFor(MediaKind::Gif) == FileType::Gif);
		CHECK(FileTypeFor(MediaKind::File) == FileType::Files);
		CHECK(FileTypeFor(MediaKind::Audio) == FileType::Audio);
		CHECK(FileTypeFor(MediaKind::Sticker) == FileType::Stickers);
		CHECK(!FileTypeFor(MediaKind::None));
		CHECK(!FileTypeFor(MediaKind::Poll));
		CHECK(!FileTypeFor(MediaKind::Location));
		CHECK(!FileTypeFor(MediaKind::Contact));
		CHECK(!FileTypeFor(MediaKind::WebPage));
		CHECK(!FileTypeFor(MediaKind::Other));
	}

	{
		auto rules = DefaultRules();
		RuleFor(rules, Source::Private).enabled = false;
		CHECK(!ShouldSave(rules, Source::Private, Key(42, 1001), FileType::Photos));
		CHECK(ShouldSave(rules, Source::Bots, Key(42, 1001), FileType::Photos));
		CHECK(ShouldSave(rules, Source::Groups, Key(42, 2001), FileType::Photos));
		CHECK(ShouldSave(rules, Source::Channels, Key(42, 3001), FileType::Photos));

		RuleFor(rules, Source::Bots).enabled = true;
		RuleFor(rules, Source::Bots).types[static_cast<std::size_t>(FileType::Voice)] = false;
		CHECK(!ShouldSave(rules, Source::Bots, Key(42, 5001), FileType::Voice));
		CHECK(ShouldSave(rules, Source::Bots, Key(42, 5001), FileType::Videos));
		RuleFor(rules, Source::Private).enabled = true;
		CHECK(ShouldSave(rules, Source::Private, Key(42, 1001), FileType::Voice));
	}

	{
		auto rules = DefaultRules();
		auto &channels = RuleFor(rules, Source::Channels);
		channels.enabled = true;
		channels.mode = SourceMode::All;
		SaveExceptions(rules, Source::Channels, SourceMode::All, { Key(42, 3001), Key(42, 3002) });
		CHECK(!ShouldSave(rules, Source::Channels, Key(42, 3001), FileType::Photos));
		CHECK(!ShouldSave(rules, Source::Channels, Key(42, 3002), FileType::Photos));
		CHECK(ShouldSave(rules, Source::Channels, Key(42, 3003), FileType::Photos));
		CHECK(ShouldSave(rules, Source::Groups, Key(42, 3001), FileType::Photos));
		CHECK(ShouldSave(rules, Source::Private, Key(42, 3001), FileType::Photos));
		CHECK(ShouldSave(rules, Source::Bots, Key(42, 3001), FileType::Photos));
		CHECK(ShouldSave(rules, Source::Channels, Key(99, 3001), FileType::Photos));

		channels.mode = SourceMode::None;
		CHECK(!ShouldSave(rules, Source::Channels, Key(42, 3003), FileType::Photos));
		CHECK(!ShouldSave(rules, Source::Channels, Key(42, 3001), FileType::Photos));

		SaveExceptions(rules, Source::Channels, SourceMode::None, { Key(42, 3007), Key(42, 3008) });
		CHECK(ShouldSave(rules, Source::Channels, Key(42, 3007), FileType::Photos));
		CHECK(ShouldSave(rules, Source::Channels, Key(42, 3008), FileType::Photos));
		CHECK(!ShouldSave(rules, Source::Channels, Key(42, 3003), FileType::Photos));

		channels.mode = SourceMode::All;
		CHECK(channels.excluded.contains(Key(42, 3001)));
		CHECK(channels.excluded.contains(Key(42, 3002)));
		CHECK(!ShouldSave(rules, Source::Channels, Key(42, 3001), FileType::Photos));
		CHECK(ShouldSave(rules, Source::Channels, Key(42, 3003), FileType::Photos));

		channels.mode = SourceMode::None;
		CHECK(channels.included.contains(Key(42, 3007)));
		CHECK(channels.included.contains(Key(42, 3008)));

		SaveExceptions(rules, Source::Channels, SourceMode::None, { Key(42, 3001) });
		CHECK(rules.sources[static_cast<std::size_t>(Source::Channels)].included.contains(Key(42, 3001)));
		CHECK(!rules.sources[static_cast<std::size_t>(Source::Channels)].excluded.contains(Key(42, 3001)));
		CHECK(rules.sources[static_cast<std::size_t>(Source::Channels)].excluded.contains(Key(42, 3002)));

		RemoveException(rules, Source::Channels, SourceMode::None, Key(42, 3001));
		CHECK(!rules.sources[static_cast<std::size_t>(Source::Channels)].included.contains(Key(42, 3001)));
		CHECK(!rules.sources[static_cast<std::size_t>(Source::Channels)].excluded.contains(Key(42, 3001)));
	}

	{
		const auto largeAccount = std::uint64_t(9007199254740993ULL);
		const auto largePeer = std::uint64_t(18446744073709551615ULL);
		auto rules = DefaultRules();
		RuleFor(rules, Source::Bots).mode = SourceMode::None;
		SaveExceptions(rules, Source::Bots, SourceMode::None, {
			Key(42, 777),
			Key(42, 778),
		});
		SaveExceptions(rules, Source::Bots, SourceMode::All, {
			Key(largeAccount, largePeer),
			Key(largeAccount, largePeer),
			Key(1, 2),
		});
		const auto json = Encode(rules);
		CHECK(json.find("\"version\":1") != std::string::npos);
		CHECK(json.find("\"exclude\"") != std::string::npos);
		CHECK(json.find("\"include\"") != std::string::npos);
		const auto loaded = Decode(json);
		CHECK(RuleFor(loaded, Source::Bots).mode == SourceMode::None);
		CHECK(RuleFor(loaded, Source::Bots).excluded.size() == 2);
		CHECK(RuleFor(loaded, Source::Bots).excluded.contains(Key(largeAccount, largePeer)));
		CHECK(RuleFor(loaded, Source::Bots).excluded.contains(Key(1, 2)));
		CHECK(RuleFor(loaded, Source::Bots).included.contains(Key(42, 777)));
		CHECK(ShouldSave(loaded, Source::Bots, Key(42, 777), FileType::Photos));
		CHECK(!ShouldSave(loaded, Source::Bots, Key(42, 999), FileType::Photos));
		CHECK(!ShouldSave(loaded, Source::Bots, Key(largeAccount, largePeer), FileType::Photos));
		auto allMode = loaded;
		RuleFor(allMode, Source::Bots).mode = SourceMode::All;
		CHECK(!ShouldSave(allMode, Source::Bots, Key(largeAccount, largePeer), FileType::Photos));
		CHECK(!ShouldSave(allMode, Source::Bots, Key(1, 2), FileType::Photos));
		CHECK(ShouldSave(allMode, Source::Bots, Key(42, 777), FileType::Photos));
	}

	{
		const auto broken = Decode("{not json");
		const auto defaults = DefaultRules();
		CHECK(RuleFor(broken, Source::Private).enabled == RuleFor(defaults, Source::Private).enabled);
		CHECK(RuleFor(broken, Source::Channels).mode == SourceMode::All);
		const auto partial = Decode(R"({"version":1,"sources":{"groups":{"enabled":false,"mode":"none","types":{"photos":false,"videos":"bad"}}}})");
		CHECK(!RuleFor(partial, Source::Groups).enabled);
		CHECK(RuleFor(partial, Source::Groups).mode == SourceMode::None);
		CHECK(!RuleFor(partial, Source::Groups).types[static_cast<std::size_t>(FileType::Photos)]);
		CHECK(RuleFor(partial, Source::Groups).types[static_cast<std::size_t>(FileType::Videos)]);
		CHECK(RuleFor(partial, Source::Private).enabled);
	}

	if (Failures != 0) {
		std::cerr << Failures << " check(s) failed.\n";
		return 1;
	}
	std::cout << "deleted_saver: all checks passed\n";
	return 0;
}
