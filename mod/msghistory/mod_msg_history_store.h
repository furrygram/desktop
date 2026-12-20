/*
This file is part of a custom tdesktop modification.
It is kept outside the official Telegram source tree.
*/
#pragma once

#include "mod/msghistory/mod_msg_history_logic.h"

#include <QtCore/QString>

#include <vector>

namespace Mod::MessageHistory::Store {

[[nodiscard]] QString DatabasePath();
[[nodiscard]] QString MediaDirectory();

void EnsureLoaded();
[[nodiscard]] const Logic::Database &GetDatabase();
void Append(Logic::Operation operation);

[[nodiscard]] std::vector<Logic::Record> Deleted(
	std::uint64_t accountId,
	std::uint64_t peerId,
	std::uint32_t topicId);
[[nodiscard]] bool HasDeleted(
	std::uint64_t accountId,
	std::uint64_t peerId,
	std::uint32_t topicId);
[[nodiscard]] std::vector<Logic::Record> Revisions(
	std::uint64_t accountId,
	std::uint64_t peerId,
	std::uint32_t msgId);
[[nodiscard]] bool HasRevisions(
	std::uint64_t accountId,
	std::uint64_t peerId,
	std::uint32_t msgId);
void ClearDeleted(
	std::uint64_t accountId,
	std::uint64_t peerId,
	std::uint32_t topicId);
void RemoveDeleted(const Logic::Record &record);
void RemoveRevision(const Logic::Record &record);
void Compact();

[[nodiscard]] QString MediaFilePath(const QString &relativePath);
bool RemoveFile(const QString &relativePath);

} // namespace Mod::MessageHistory::Store
