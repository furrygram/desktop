/*
This file is part of a custom tdesktop modification.
It is kept outside the official Telegram source tree.
*/
#pragma once

#include "mod/msghistory/mod_msg_history_logic.h"

#include <QtCore/QByteArray>
#include <QtCore/QString>

#include <cstdint>
#include <map>
#include <optional>
#include <vector>

namespace Mod::MessageHistory::Store {

[[nodiscard]] QString DatabasePath();
[[nodiscard]] QString PendingMediaDirectory();
[[nodiscard]] QString BlobDirectoryPath();

void EnsureLoaded();
[[nodiscard]] const Logic::Database &GetDatabase(bool validateBlobs = true);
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
[[nodiscard]] std::optional<std::vector<Logic::Operation>> RemoveRecordsBatch(
	const std::vector<Logic::Operation> &operations);
[[nodiscard]] std::optional<std::uint32_t> RemoveFilesBatch(
	const std::vector<std::u16string> &paths);
[[nodiscard]] std::uint64_t ReusableDatabaseBytes();
void Compact();
void PruneUnreferencedMedia();

[[nodiscard]] std::map<std::u16string, std::uint64_t> MediaFileSizes(
	bool validateBlobs = true);
[[nodiscard]] std::uint64_t MediaTotalBytes();
[[nodiscard]] bool PutMedia(
	const QString &relativePath,
	const QByteArray &data);
[[nodiscard]] QByteArray MediaData(const QString &relativePath);
[[nodiscard]] bool ImportPendingMedia(
	const QString &relativePath,
	std::uint64_t expectedSize);
void ResumePendingMedia();
[[nodiscard]] bool RemoveFile(const QString &relativePath);

} // namespace Mod::MessageHistory::Store
