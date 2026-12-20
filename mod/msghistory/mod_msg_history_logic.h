/*
This file is part of a custom tdesktop modification.
It is kept outside the official Telegram source tree.
*/
#pragma once

#include <cstdint>
#include <string>
#include <string_view>
#include <vector>

namespace Mod::MessageHistory::Logic {

enum class Kind : std::uint8_t {
	Deleted = 1,
	Revision = 2,
};

enum class MediaKind : std::uint8_t {
	None = 0,
	Photo,
	Video,
	VideoMessage,
	Voice,
	Gif,
	Sticker,
	Audio,
	File,
	Poll,
	Location,
	Contact,
	WebPage,
	Other,
};

enum class MediaStorage : std::uint8_t {
	None = 0,
	Pending,
	Stored,
	Unavailable,
};

namespace Flag {
	constexpr std::uint32_t Outgoing = 1u << 0;
	constexpr std::uint32_t Service = 1u << 1;
	constexpr std::uint32_t Local = 1u << 2;
	constexpr std::uint32_t Regular = 1u << 3;
	constexpr std::uint32_t Silent = 1u << 4;
	constexpr std::uint32_t Pinned = 1u << 5;
	constexpr std::uint32_t Post = 1u << 6;
	constexpr std::uint32_t HideEdited = 1u << 7;
	constexpr std::uint32_t Forwarded = 1u << 8;
	constexpr std::uint32_t HasReply = 1u << 9;
} // namespace Flag

struct Entity {
	std::uint8_t type = 0;
	std::int32_t offset = 0;
	std::int32_t length = 0;
	std::u16string data;

	friend bool operator==(const Entity &, const Entity &) = default;
};

struct MediaInfo {
	MediaKind kind = MediaKind::None;
	MediaStorage storage = MediaStorage::None;
	std::uint64_t id = 0;
	std::uint64_t accessHash = 0;
	std::int32_t dcId = 0;
	// MTProto file references are temporary and must be refreshed while a
	// source message is still available. They are never treated as archival.
	std::u16string fileReference;
	std::u16string sha256;
	std::u16string fileName;
	std::u16string mimeType;
	std::u16string relativePath;
	std::uint64_t size = 0;
	std::uint32_t duration = 0;
	std::uint32_t width = 0;
	std::uint32_t height = 0;
};

struct Record {
	std::uint64_t accountId = 0;
	std::uint64_t peerId = 0;
	std::uint64_t fromId = 0;
	std::uint64_t replyPeerId = 0;
	std::uint64_t groupedId = 0;
	std::uint32_t msgId = 0;
	std::uint32_t topicId = 0;
	std::uint32_t replyMsgId = 0;
	std::uint32_t replyTopId = 0;
	std::uint32_t date = 0;
	std::uint32_t editDate = 0;
	std::uint32_t flags = 0;
	Kind kind = Kind::Deleted;
	std::u16string postAuthor;
	std::u16string text;
	std::vector<Entity> entities;
	MediaInfo media;
};

enum class OpType : std::uint8_t {
	UpsertDeleted = 1,
	AddRevision = 2,
	ClearDeleted = 3,
	RemoveDeleted = 4,
	RemoveRevision = 5,
};

struct Operation {
	OpType type = OpType::UpsertDeleted;
	Record record;
	std::uint64_t accountId = 0;
	std::uint64_t peerId = 0;
	std::uint32_t topicId = 0;
};

[[nodiscard]] bool SameDeletedKey(const Record &a, const Record &b);
[[nodiscard]] bool SameDeletedKey(
	const Record &record,
	std::uint64_t accountId,
	std::uint64_t peerId,
	std::uint32_t msgId);
[[nodiscard]] bool SameRevisionContent(const Record &a, const Record &b);
[[nodiscard]] bool SameRevisionRecord(const Record &a, const Record &b);

class Database {
public:
	void apply(Operation operation);
	void applyAll(std::string_view log);

	[[nodiscard]] std::vector<Record> deletedFor(
		std::uint64_t accountId,
		std::uint64_t peerId,
		std::uint32_t topicId) const;
	[[nodiscard]] bool hasDeleted(
		std::uint64_t accountId,
		std::uint64_t peerId,
		std::uint32_t topicId) const;
	[[nodiscard]] std::vector<Record> revisionsFor(
		std::uint64_t accountId,
		std::uint64_t peerId,
		std::uint32_t msgId) const;
	[[nodiscard]] bool hasRevisions(
		std::uint64_t accountId,
		std::uint64_t peerId,
		std::uint32_t msgId) const;
	[[nodiscard]] const std::vector<Record> &deleted() const;
	[[nodiscard]] const std::vector<Record> &revisions() const;

private:
	std::vector<Record> _deleted;
	std::vector<Record> _revisions;
};

[[nodiscard]] std::string EncodeOperation(const Operation &operation);
[[nodiscard]] Operation UpsertDeletedOp(Record record);
[[nodiscard]] Operation AddRevisionOp(Record record);
[[nodiscard]] Operation RemoveDeletedOp(Record record);
[[nodiscard]] Operation RemoveRevisionOp(Record record);
[[nodiscard]] Operation ClearDeletedOp(
	std::uint64_t accountId,
	std::uint64_t peerId,
	std::uint32_t topicId);

} // namespace Mod::MessageHistory::Logic
