/*
This file is part of a custom tdesktop modification.
It is kept outside the official Telegram source tree.
*/
#pragma once

#include "mod/msghistory/mod_msg_history_logic.h"

#include <cstdint>
#include <map>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

namespace Mod::Storage {
class Database;
} // namespace Mod::Storage

namespace Mod::MessageHistory::Storage {

struct MediaRef {
	std::string blobHash;
	std::uint64_t size = 0;
};

struct MediaRecord {
	std::string relativePath;
	std::string blobHash;
	std::uint64_t size = 0;
};

struct LegacyMediaBlob {
	std::string relativePath;
	std::string data;
	std::uint64_t size = 0;
};

struct MediaMapping {
	std::string relativePath;
	std::string blobHash;
	std::uint64_t size = 0;
};

[[nodiscard]] bool Initialize(Mod::Storage::Database &db);
[[nodiscard]] bool ImportLegacy(
	Mod::Storage::Database &db,
	const Logic::Database &legacy);

[[nodiscard]] bool UpsertDeleted(
	Mod::Storage::Database &db,
	const Logic::Record &record);
[[nodiscard]] bool AddRevision(
	Mod::Storage::Database &db,
	const Logic::Record &record);
[[nodiscard]] bool ClearDeleted(
	Mod::Storage::Database &db,
	std::uint64_t accountId,
	std::uint64_t peerId,
	std::uint32_t topicId);
[[nodiscard]] bool RemoveDeleted(
	Mod::Storage::Database &db,
	const Logic::Record &record,
	bool *removed = nullptr);
[[nodiscard]] bool RemoveRevision(
	Mod::Storage::Database &db,
	const Logic::Record &record,
	bool *removed = nullptr);
// Each chunk is atomic; the returned operations are only committed removals.
[[nodiscard]] std::optional<std::vector<Logic::Operation>> RemoveHistoryBatch(
	Mod::Storage::Database &db,
	const std::vector<Logic::Operation> &operations);

[[nodiscard]] std::vector<Logic::Record> Deleted(
	Mod::Storage::Database &db,
	std::uint64_t accountId,
	std::uint64_t peerId,
	std::uint32_t topicId);
[[nodiscard]] bool HasDeleted(
	Mod::Storage::Database &db,
	std::uint64_t accountId,
	std::uint64_t peerId,
	std::uint32_t topicId);
[[nodiscard]] std::vector<Logic::Record> Revisions(
	Mod::Storage::Database &db,
	std::uint64_t accountId,
	std::uint64_t peerId,
	std::uint32_t msgId);
[[nodiscard]] bool HasRevisions(
	Mod::Storage::Database &db,
	std::uint64_t accountId,
	std::uint64_t peerId,
	std::uint32_t msgId);
[[nodiscard]] bool LoadAll(
	Mod::Storage::Database &db,
	std::vector<Logic::Record> &deleted,
	std::vector<Logic::Record> &revisions);

[[nodiscard]] bool PutMedia(
	Mod::Storage::Database &db,
	std::string_view relativePath,
	std::string_view blobHash,
	std::uint64_t size);
[[nodiscard]] std::optional<MediaRef> GetMediaRef(
	Mod::Storage::Database &db,
	std::string_view relativePath);
[[nodiscard]] bool HasMedia(
	Mod::Storage::Database &db,
	std::string_view relativePath);
[[nodiscard]] bool RemoveMedia(
	Mod::Storage::Database &db,
	std::string_view relativePath);
// Re-check references against both history tables inside the transaction.
// Returns removed mappings, never mappings that still have a live reference.
[[nodiscard]] std::optional<std::vector<MediaRecord>> RemoveUnreferencedMediaBatch(
	Mod::Storage::Database &db,
	const std::vector<std::string> &relativePaths);
[[nodiscard]] std::optional<bool> MediaHashReferenced(
	Mod::Storage::Database &db,
	std::string_view blobHash);
[[nodiscard]] std::uint64_t ReusableDatabaseBytes(Mod::Storage::Database &db);
[[nodiscard]] std::vector<std::string> MediaKeys(
	Mod::Storage::Database &db);
[[nodiscard]] std::vector<std::string> MediaHashes(
	Mod::Storage::Database &db);
[[nodiscard]] std::vector<MediaRecord> MediaRecords(
	Mod::Storage::Database &db);
[[nodiscard]] std::map<std::string, std::uint64_t> MediaSizes(
	Mod::Storage::Database &db);
[[nodiscard]] std::uint64_t MediaTotalBytes(
	Mod::Storage::Database &db);

[[nodiscard]] bool HasLegacyMediaBlobs(Mod::Storage::Database &db);
[[nodiscard]] std::vector<LegacyMediaBlob> ReadLegacyMediaBlobs(
	Mod::Storage::Database &db);
[[nodiscard]] bool ReplaceLegacyMediaTable(
	Mod::Storage::Database &db,
	const std::vector<MediaMapping> &mappings);
[[nodiscard]] bool ClearBrokenMedia(
	Mod::Storage::Database &db,
	const std::vector<std::string> &relativePaths);
[[nodiscard]] bool Vacuum(Mod::Storage::Database &db);

} // namespace Mod::MessageHistory::Storage
