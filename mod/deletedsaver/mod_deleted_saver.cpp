/*
This file is part of a custom tdesktop modification.
It is kept outside the official Telegram source tree.
*/
#include "mod/deletedsaver/mod_deleted_saver.h"

#include "mod/localization/mod_localization.h"
#include "mod/storage/mod_storage_qt.h"

#include "data/data_peer.h"
#include "data/data_user.h"

#include <utility>

namespace Mod::DeletedSaver {
namespace {

constexpr auto kConfigKey = "message_history.deleted_file_saver_v1";

struct State {
	rpl::variable<Rules> value;

	State()
	: value(Load()) {
	}

	[[nodiscard]] static Rules Load() {
		const auto raw = Mod::Storage::ConfigGetString(kConfigKey);
		if (!raw || raw->isEmpty()) {
			return Logic::DefaultRules();
		}
		return Logic::Decode(raw->toStdString());
	}

	void Update(Fn<void(Rules &)> change) {
		auto next = value.current();
		change(next);
		Mod::Storage::ConfigSet(
			kConfigKey,
			QString::fromStdString(Logic::Encode(next)));
		value = std::move(next);
	}
};

[[nodiscard]] State &Instance() {
	static auto result = new State();
	return *result;
}

} // namespace

Rules GetRules() {
	return Instance().value.current();
}

rpl::producer<Rules> RulesValue() {
	return Instance().value.value();
}

void SetSourceEnabled(Source source, bool value) {
	Instance().Update([=](Rules &rules) {
		Logic::RuleFor(rules, source).enabled = value;
	});
}

void SetFileType(Source source, FileType type, bool value) {
	Instance().Update([=](Rules &rules) {
		Logic::RuleFor(rules, source).types[Logic::FileTypeIndex(type)] = value;
	});
}

void SetSourceMode(Source source, SourceMode mode) {
	Instance().Update([=](Rules &rules) {
		Logic::RuleFor(rules, source).mode = mode;
	});
}

void SaveExceptions(
		Source source,
		SourceMode listFor,
		std::vector<PeerKey> peers) {
	Instance().Update([=](Rules &rules) {
		Logic::SaveExceptions(rules, source, listFor, std::move(peers));
	});
}

void RemoveException(Source source, SourceMode listFor, PeerKey peer) {
	Instance().Update([=](Rules &rules) {
		Logic::RemoveException(rules, source, listFor, peer);
	});
}

std::vector<PeerKey> ExceptionsFor(
		Source source,
		SourceMode listFor,
		std::uint64_t accountId) {
	const auto rules = GetRules();
	const auto &rule = Logic::RuleFor(rules, source);
	const auto &list = (listFor == SourceMode::All)
		? rule.excluded
		: rule.included;
	auto result = std::vector<PeerKey>();
	for (const auto &key : list) {
		if (key.accountId == accountId) {
			result.push_back(key);
		}
	}
	return result;
}

Source SourceForPeer(PeerData *peer) {
	if (peer) {
		if (const auto user = peer->asUser()) {
			return user->isBot() ? Source::Bots : Source::Private;
		}
		if (peer->isMegagroup() || peer->isChat()) {
			return Source::Groups;
		}
		return Source::Channels;
	}
	return Source::Private;
}

bool PeerMatchesSource(Source source, PeerData *peer) {
	if (!peer
		|| peer->isSelf()
		|| peer->isServiceUser()
		|| peer->isRepliesChat()
		|| peer->isVerifyCodes()) {
		return false;
	}
	switch (source) {
	case Source::Private: {
		const auto user = peer->asUser();
		return user && !user->isBot();
	}
	case Source::Bots: {
		const auto user = peer->asUser();
		return user && user->isBot();
	}
	case Source::Groups:
		return peer->isChat() || peer->isMegagroup();
	case Source::Channels:
		return peer->isChannel() && !peer->isMegagroup();
	}
	return false;
}

bool ShouldCaptureFile(
		std::uint64_t accountId,
		PeerData *peer,
		MessageHistory::Logic::MediaKind kind) {
	const auto type = Logic::FileTypeFor(kind);
	if (!type) {
		return false;
	}
	if (!peer) {
		return false;
	}
	return Logic::ShouldSave(
		GetRules(),
		SourceForPeer(peer),
		PeerKey{ accountId, peer->id.value },
		*type);
}

QString SourceTitle(Source source) {
	using String = Localization::String;
	switch (source) {
	case Source::Private: return Localization::Tr(String::DeletedFilesSourcePrivate);
	case Source::Bots: return Localization::Tr(String::DeletedFilesSourceBots);
	case Source::Groups: return Localization::Tr(String::DeletedFilesSourceGroups);
	case Source::Channels: return Localization::Tr(String::DeletedFilesSourceChannels);
	}
	return {};
}

QString SourceDescription(Source source) {
	using String = Localization::String;
	switch (source) {
	case Source::Private: return Localization::Tr(String::DeletedFilesDescriptionPrivate);
	case Source::Bots: return Localization::Tr(String::DeletedFilesDescriptionBots);
	case Source::Groups: return Localization::Tr(String::DeletedFilesDescriptionGroups);
	case Source::Channels: return Localization::Tr(String::DeletedFilesDescriptionChannels);
	}
	return {};
}

QString SourceHeading(Source source) {
	using String = Localization::String;
	switch (source) {
	case Source::Private: return Localization::Tr(String::DeletedFilesHeadingPrivate);
	case Source::Bots: return Localization::Tr(String::DeletedFilesHeadingBots);
	case Source::Groups: return Localization::Tr(String::DeletedFilesHeadingGroups);
	case Source::Channels: return Localization::Tr(String::DeletedFilesHeadingChannels);
	}
	return {};
}

QString SourceDisabledStatus(Source source) {
	using String = Localization::String;
	switch (source) {
	case Source::Private: return Localization::Tr(String::DeletedFilesDisabledPrivate);
	case Source::Bots: return Localization::Tr(String::DeletedFilesDisabledBots);
	case Source::Groups: return Localization::Tr(String::DeletedFilesDisabledGroups);
	case Source::Channels: return Localization::Tr(String::DeletedFilesDisabledChannels);
	}
	return {};
}

QString FileTypeTitle(FileType type) {
	using String = Localization::String;
	switch (type) {
	case FileType::Photos: return Localization::Tr(String::DeletedFilesTypePhotos);
	case FileType::Videos: return Localization::Tr(String::DeletedFilesTypeVideos);
	case FileType::Voice: return Localization::Tr(String::DeletedFilesTypeVoice);
	case FileType::Gif: return Localization::Tr(String::DeletedFilesTypeGif);
	case FileType::Files: return Localization::Tr(String::DeletedFilesTypeFiles);
	case FileType::Audio: return Localization::Tr(String::DeletedFilesTypeAudio);
	case FileType::Stickers: return Localization::Tr(String::DeletedFilesTypeStickers);
	}
	return {};
}

QString ModeAllTitle() {
	return Localization::Tr(Localization::String::DeletedFilesModeAll);
}

QString ModeNoneTitle() {
	return Localization::Tr(Localization::String::DeletedFilesModeNone);
}

QString ModeAllHelp(Source source) {
	using String = Localization::String;
	switch (source) {
	case Source::Private: return Localization::Tr(String::DeletedFilesModeAllHelpPrivate);
	case Source::Bots: return Localization::Tr(String::DeletedFilesModeAllHelpBots);
	case Source::Groups: return Localization::Tr(String::DeletedFilesModeAllHelpGroups);
	case Source::Channels: return Localization::Tr(String::DeletedFilesModeAllHelpChannels);
	}
	return {};
}

QString ModeNoneHelp(Source source) {
	using String = Localization::String;
	switch (source) {
	case Source::Private: return Localization::Tr(String::DeletedFilesModeNoneHelpPrivate);
	case Source::Bots: return Localization::Tr(String::DeletedFilesModeNoneHelpBots);
	case Source::Groups: return Localization::Tr(String::DeletedFilesModeNoneHelpGroups);
	case Source::Channels: return Localization::Tr(String::DeletedFilesModeNoneHelpChannels);
	}
	return {};
}

QString ExcludeActionTitle() {
	return Localization::Tr(Localization::String::DeletedFilesAlwaysExclude);
}

QString IncludeActionTitle() {
	return Localization::Tr(Localization::String::DeletedFilesOnlyFromSelected);
}

QString ExcludeHelp(Source source) {
	using String = Localization::String;
	switch (source) {
	case Source::Private: return Localization::Tr(String::DeletedFilesExcludeHelpPrivate);
	case Source::Bots: return Localization::Tr(String::DeletedFilesExcludeHelpBots);
	case Source::Groups: return Localization::Tr(String::DeletedFilesExcludeHelpGroups);
	case Source::Channels: return Localization::Tr(String::DeletedFilesExcludeHelpChannels);
	}
	return {};
}

QString IncludeHelp(Source source) {
	using String = Localization::String;
	switch (source) {
	case Source::Private: return Localization::Tr(String::DeletedFilesIncludeHelpPrivate);
	case Source::Bots: return Localization::Tr(String::DeletedFilesIncludeHelpBots);
	case Source::Groups: return Localization::Tr(String::DeletedFilesIncludeHelpGroups);
	case Source::Channels: return Localization::Tr(String::DeletedFilesIncludeHelpChannels);
	}
	return {};
}

QString ExceptionsSectionTitle() {
	return Localization::Tr(Localization::String::DeletedFilesExceptions);
}

QString FileTypesSectionTitle() {
	return Localization::Tr(Localization::String::DeletedFilesFileTypes);
}

QString AddExceptionLabel() {
	return Localization::Tr(Localization::String::DeletedFilesAddException);
}

QString RemoveExceptionLabel() {
	return Localization::Tr(Localization::String::DeletedFilesRemove);
}

QString ExcludedBoxTitle(Source source) {
	using String = Localization::String;
	switch (source) {
	case Source::Private: return Localization::Tr(String::DeletedFilesExcludeBoxPrivate);
	case Source::Bots: return Localization::Tr(String::DeletedFilesExcludeBoxBots);
	case Source::Groups: return Localization::Tr(String::DeletedFilesExcludeBoxGroups);
	case Source::Channels: return Localization::Tr(String::DeletedFilesExcludeBoxChannels);
	}
	return {};
}

QString IncludedBoxTitle(Source source) {
	using String = Localization::String;
	switch (source) {
	case Source::Private: return Localization::Tr(String::DeletedFilesIncludeBoxPrivate);
	case Source::Bots: return Localization::Tr(String::DeletedFilesIncludeBoxBots);
	case Source::Groups: return Localization::Tr(String::DeletedFilesIncludeBoxGroups);
	case Source::Channels: return Localization::Tr(String::DeletedFilesIncludeBoxChannels);
	}
	return {};
}

QString InaccessibleChatLabel() {
	return Localization::Tr(Localization::String::DeletedFilesInaccessibleChat);
}

QString DeletedFilesSectionTitle() {
	return Localization::Tr(Localization::String::DeletedFilesSection);
}

QString DeletedFilesHelp() {
	return Localization::Tr(Localization::String::DeletedFilesHelp);
}

QString BotsHelp() {
	return Localization::Tr(Localization::String::DeletedFilesBotsHelp);
}

} // namespace Mod::DeletedSaver
