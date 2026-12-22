/*
This file is part of a custom tdesktop modification.
It is kept outside the official Telegram source tree.
*/
#pragma once

#include "mod/deletedsaver/mod_deleted_saver_logic.h"

#include "rpl/rpl.h"

#include <QtCore/QString>

#include <cstdint>
#include <optional>
#include <vector>

class PeerData;

namespace Mod::DeletedSaver {

using Logic::FileType;
using Logic::PeerKey;
using Logic::Rules;
using Logic::Source;
using Logic::SourceMode;

[[nodiscard]] Rules GetRules();
[[nodiscard]] rpl::producer<Rules> RulesValue();

void SetSourceEnabled(Source source, bool value);
void SetFileType(Source source, FileType type, bool value);
void SetSourceMode(Source source, SourceMode mode);
void SaveExceptions(
	Source source,
	SourceMode listFor,
	std::vector<PeerKey> peers);
void RemoveException(Source source, SourceMode listFor, PeerKey peer);
[[nodiscard]] std::vector<PeerKey> ExceptionsFor(
	Source source,
	SourceMode listFor,
	std::uint64_t accountId);

[[nodiscard]] Source SourceForPeer(PeerData *peer);
[[nodiscard]] bool PeerMatchesSource(Source source, PeerData *peer);
[[nodiscard]] bool ShouldCaptureFile(
	std::uint64_t accountId,
	PeerData *peer,
	MessageHistory::Logic::MediaKind kind);

[[nodiscard]] QString SourceTitle(Source source);
[[nodiscard]] QString SourceDescription(Source source);
[[nodiscard]] QString SourceHeading(Source source);
[[nodiscard]] QString SourceDisabledStatus(Source source);
[[nodiscard]] QString FileTypeTitle(FileType type);
[[nodiscard]] QString ModeAllTitle();
[[nodiscard]] QString ModeNoneTitle();
[[nodiscard]] QString ModeAllHelp(Source source);
[[nodiscard]] QString ModeNoneHelp(Source source);
[[nodiscard]] QString ExcludeActionTitle();
[[nodiscard]] QString IncludeActionTitle();
[[nodiscard]] QString ExcludeHelp(Source source);
[[nodiscard]] QString IncludeHelp(Source source);
[[nodiscard]] QString ExceptionsSectionTitle();
[[nodiscard]] QString FileTypesSectionTitle();
[[nodiscard]] QString AddExceptionLabel();
[[nodiscard]] QString RemoveExceptionLabel();
[[nodiscard]] QString ExcludedBoxTitle(Source source);
[[nodiscard]] QString IncludedBoxTitle(Source source);
[[nodiscard]] QString InaccessibleChatLabel();
[[nodiscard]] QString DeletedFilesSectionTitle();
[[nodiscard]] QString DeletedFilesHelp();
[[nodiscard]] QString BotsHelp();

} // namespace Mod::DeletedSaver
