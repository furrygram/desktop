/*
This file is part of a custom tdesktop modification.
It is kept outside the official Telegram source tree.
*/
#include "mod/msghistory/mod_msg_history_logic.h"

#include <algorithm>
#include <cstring>
#include <limits>

namespace Mod::MessageHistory::Logic {
namespace {

constexpr auto kOpMagic = std::string_view("VGMHOP01", 8);
constexpr auto kFormatVersion = std::uint32_t(1);
constexpr auto kMaxStringLength = std::uint32_t(16 * 1024 * 1024);
constexpr auto kMaxCollectionSize = std::uint32_t(100000);

class Writer final {
public:
	void u8(std::uint8_t value) {
		_data.push_back(static_cast<char>(value));
	}
	void u32(std::uint32_t value) {
		for (auto i = 0; i != 4; ++i) {
			_data.push_back(static_cast<char>((value >> (i * 8)) & 0xFF));
		}
	}
	void i32(std::int32_t value) {
		u32(static_cast<std::uint32_t>(value));
	}
	void u64(std::uint64_t value) {
		for (auto i = 0; i != 8; ++i) {
			_data.push_back(static_cast<char>((value >> (i * 8)) & 0xFF));
		}
	}
	void string(const std::u16string &value) {
		const auto length = std::uint32_t(std::min<std::size_t>(
			value.size(),
			kMaxStringLength));
		u32(length);
		for (auto i = 0; i != length; ++i) {
			const auto ch = static_cast<std::uint16_t>(value[i]);
			u8(static_cast<std::uint8_t>(ch & 0xFF));
			u8(static_cast<std::uint8_t>((ch >> 8) & 0xFF));
		}
	}
	void raw(std::string_view data) {
		_data.append(data.data(), data.size());
	}
	[[nodiscard]] std::string take() {
		return std::move(_data);
	}

private:
	std::string _data;
};

class Reader final {
public:
	explicit Reader(std::string_view data) : _data(data) {
	}
	[[nodiscard]] bool u8(std::uint8_t &value) {
		if (_offset >= _data.size()) {
			return false;
		}
		value = static_cast<std::uint8_t>(_data[_offset++]);
		return true;
	}
	[[nodiscard]] bool u32(std::uint32_t &value) {
		if (_data.size() - _offset < 4) {
			return false;
		}
		value = 0;
		for (auto i = 0; i != 4; ++i) {
			value |= std::uint32_t(
				static_cast<std::uint8_t>(_data[_offset++])) << (i * 8);
		}
		return true;
	}
	[[nodiscard]] bool i32(std::int32_t &value) {
		auto raw = std::uint32_t();
		if (!u32(raw)) {
			return false;
		}
		value = static_cast<std::int32_t>(raw);
		return true;
	}
	[[nodiscard]] bool u64(std::uint64_t &value) {
		if (_data.size() - _offset < 8) {
			return false;
		}
		value = 0;
		for (auto i = 0; i != 8; ++i) {
			value |= std::uint64_t(
				static_cast<std::uint8_t>(_data[_offset++])) << (i * 8);
		}
		return true;
	}
	[[nodiscard]] bool string(std::u16string &value) {
		auto length = std::uint32_t();
		if (!u32(length) || length > kMaxStringLength) {
			return false;
		}
		if (_data.size() - _offset < std::size_t(length) * 2) {
			return false;
		}
		value.resize(length);
		for (auto i = 0; i != length; ++i) {
			const auto low = static_cast<std::uint8_t>(_data[_offset++]);
			const auto high = static_cast<std::uint8_t>(_data[_offset++]);
			value[i] = static_cast<char16_t>(low | (high << 8));
		}
		return true;
	}
	[[nodiscard]] bool raw(
			std::size_t size,
			std::string_view &value) {
		if (_data.size() - _offset < size) {
			return false;
		}
		value = _data.substr(_offset, size);
		_offset += size;
		return true;
	}
	[[nodiscard]] std::size_t remaining() const {
		return _data.size() - _offset;
	}
	[[nodiscard]] std::string_view rest() const {
		return _data.substr(_offset);
	}
	[[nodiscard]] bool atEnd() const {
		return _offset == _data.size();
	}

private:
	std::string_view _data;
	std::size_t _offset = 0;
};

void WriteEntity(Writer &writer, const Entity &entity) {
	writer.u8(entity.type);
	writer.i32(entity.offset);
	writer.i32(entity.length);
	writer.string(entity.data);
}

bool ReadEntity(Reader &reader, Entity &entity) {
	return reader.u8(entity.type)
		&& reader.i32(entity.offset)
		&& reader.i32(entity.length)
		&& reader.string(entity.data);
}

void WriteMedia(Writer &writer, const MediaInfo &media) {
	writer.u8(static_cast<std::uint8_t>(media.kind));
	writer.u8(static_cast<std::uint8_t>(media.storage));
	writer.u64(media.id);
	writer.u64(media.accessHash);
	writer.i32(media.dcId);
	writer.string(media.fileReference);
	writer.string(media.sha256);
	writer.string(media.fileName);
	writer.string(media.mimeType);
	writer.string(media.relativePath);
	writer.u64(media.size);
	writer.u32(media.duration);
	writer.u32(media.width);
	writer.u32(media.height);
}

bool ReadMedia(Reader &reader, MediaInfo &media) {
	auto kind = std::uint8_t();
	auto storage = std::uint8_t();
	if (!reader.u8(kind)
		|| !reader.u8(storage)
		|| !reader.u64(media.id)
		|| !reader.u64(media.accessHash)
		|| !reader.i32(media.dcId)
		|| !reader.string(media.fileReference)
		|| !reader.string(media.sha256)
		|| !reader.string(media.fileName)
		|| !reader.string(media.mimeType)
		|| !reader.string(media.relativePath)
		|| !reader.u64(media.size)
		|| !reader.u32(media.duration)
		|| !reader.u32(media.width)
		|| !reader.u32(media.height)) {
		return false;
	}
	if (kind > static_cast<std::uint8_t>(MediaKind::Other)
		|| storage > static_cast<std::uint8_t>(MediaStorage::Unavailable)) {
		return false;
	}
	media.kind = static_cast<MediaKind>(kind);
	media.storage = static_cast<MediaStorage>(storage);
	return true;
}

void WriteRecord(Writer &writer, const Record &record) {
	writer.u64(record.accountId);
	writer.u64(record.peerId);
	writer.u64(record.fromId);
	writer.u64(record.replyPeerId);
	writer.u64(record.groupedId);
	writer.u32(record.msgId);
	writer.u32(record.topicId);
	writer.u32(record.replyMsgId);
	writer.u32(record.replyTopId);
	writer.u32(record.date);
	writer.u32(record.editDate);
	writer.u32(record.flags);
	writer.u8(static_cast<std::uint8_t>(record.kind));
	writer.string(record.postAuthor);
	writer.string(record.text);
	writer.u32(static_cast<std::uint32_t>(record.entities.size()));
	for (const auto &entity : record.entities) {
		WriteEntity(writer, entity);
	}
	WriteMedia(writer, record.media);
}

bool ReadRecord(Reader &reader, Record &record) {
	if (!reader.u64(record.accountId)
		|| !reader.u64(record.peerId)
		|| !reader.u64(record.fromId)
		|| !reader.u64(record.replyPeerId)
		|| !reader.u64(record.groupedId)
		|| !reader.u32(record.msgId)
		|| !reader.u32(record.topicId)
		|| !reader.u32(record.replyMsgId)
		|| !reader.u32(record.replyTopId)
		|| !reader.u32(record.date)
		|| !reader.u32(record.editDate)
		|| !reader.u32(record.flags)) {
		return false;
	}
	auto kind = std::uint8_t();
	if (!reader.u8(kind)
		|| (kind != static_cast<std::uint8_t>(Kind::Deleted)
			&& kind != static_cast<std::uint8_t>(Kind::Revision))
		|| !reader.string(record.postAuthor)
		|| !reader.string(record.text)) {
		return false;
	}
	record.kind = static_cast<Kind>(kind);
	auto entitiesCount = std::uint32_t();
	if (!reader.u32(entitiesCount) || entitiesCount > kMaxCollectionSize) {
		return false;
	}
	record.entities.resize(entitiesCount);
	for (auto &entity : record.entities) {
		if (!ReadEntity(reader, entity)) {
			return false;
		}
	}
	return ReadMedia(reader, record.media);
}

bool SameMediaContent(const MediaInfo &a, const MediaInfo &b) {
	return a.kind == b.kind
		&& a.id == b.id
		&& a.fileName == b.fileName
		&& a.mimeType == b.mimeType
		&& a.duration == b.duration
		&& a.size == b.size;
}

} // namespace

bool SameDeletedKey(const Record &a, const Record &b) {
	return a.accountId == b.accountId
		&& a.peerId == b.peerId
		&& a.msgId == b.msgId;
}

bool SameDeletedKey(
		const Record &record,
		std::uint64_t accountId,
		std::uint64_t peerId,
		std::uint32_t msgId) {
	return record.accountId == accountId
		&& record.peerId == peerId
		&& record.msgId == msgId;
}

bool SameRevisionContent(const Record &a, const Record &b) {
	return a.accountId == b.accountId
		&& a.peerId == b.peerId
		&& a.msgId == b.msgId
		&& a.text == b.text
		&& a.entities == b.entities
		&& a.postAuthor == b.postAuthor
		&& a.replyMsgId == b.replyMsgId
		&& a.replyPeerId == b.replyPeerId
		&& SameMediaContent(a.media, b.media);
}

bool SameRevisionRecord(const Record &a, const Record &b) {
	return SameRevisionContent(a, b)
		&& a.date == b.date
		&& a.editDate == b.editDate
		&& a.flags == b.flags
		&& a.topicId == b.topicId
		&& a.replyTopId == b.replyTopId
		&& a.groupedId == b.groupedId;
}

std::string EncodeOperation(const Operation &operation) {
	auto payload = Writer();
	payload.u8(static_cast<std::uint8_t>(operation.type));
	if (operation.type == OpType::ClearDeleted) {
		payload.u64(operation.accountId);
		payload.u64(operation.peerId);
		payload.u32(operation.topicId);
	} else {
		WriteRecord(payload, operation.record);
	}
	const auto body = payload.take();

	auto result = Writer();
	result.raw(kOpMagic);
	result.u32(kFormatVersion);
	result.u32(static_cast<std::uint32_t>(body.size()));
	result.raw(body);
	return result.take();
}

Operation UpsertDeletedOp(Record record) {
	record.kind = Kind::Deleted;
	return {
		.type = OpType::UpsertDeleted,
		.record = std::move(record),
	};
}

Operation AddRevisionOp(Record record) {
	record.kind = Kind::Revision;
	return {
		.type = OpType::AddRevision,
		.record = std::move(record),
	};
}

Operation RemoveDeletedOp(Record record) {
	record.kind = Kind::Deleted;
	return {
		.type = OpType::RemoveDeleted,
		.record = std::move(record),
	};
}

Operation RemoveRevisionOp(Record record) {
	record.kind = Kind::Revision;
	return {
		.type = OpType::RemoveRevision,
		.record = std::move(record),
	};
}

Operation ClearDeletedOp(
		std::uint64_t accountId,
		std::uint64_t peerId,
		std::uint32_t topicId) {
	return {
		.type = OpType::ClearDeleted,
		.accountId = accountId,
		.peerId = peerId,
		.topicId = topicId,
	};
}

void Database::apply(Operation operation) {
	if (operation.type == OpType::ClearDeleted) {
		const auto accountId = operation.accountId;
		const auto peerId = operation.peerId;
		const auto topicId = operation.topicId;
		_deleted.erase(
			std::remove_if(
				_deleted.begin(),
				_deleted.end(),
				[=](const Record &record) {
					return record.accountId == accountId
						&& (!peerId || record.peerId == peerId)
						&& (!topicId || record.topicId == topicId);
				}),
			_deleted.end());
		return;
	}
	auto &record = operation.record;
	if (operation.type == OpType::RemoveDeleted) {
		record.kind = Kind::Deleted;
		_deleted.erase(
			std::remove_if(
				_deleted.begin(),
				_deleted.end(),
				[&](const Record &existing) {
					return SameDeletedKey(existing, record);
				}),
			_deleted.end());
		return;
	} else if (operation.type == OpType::RemoveRevision) {
		record.kind = Kind::Revision;
		const auto i = std::find_if(
			_revisions.begin(),
			_revisions.end(),
			[&](const Record &existing) {
				return SameRevisionRecord(existing, record);
			});
		if (i != _revisions.end()) {
			_revisions.erase(i);
		}
		return;
	} else if (operation.type == OpType::UpsertDeleted) {
		record.kind = Kind::Deleted;
		const auto i = std::find_if(
			_deleted.begin(),
			_deleted.end(),
			[&](const Record &existing) {
				return SameDeletedKey(existing, record);
			});
		if (i != _deleted.end()) {
			*i = std::move(record);
		} else {
			_deleted.push_back(std::move(record));
		}
		return;
	}
	record.kind = Kind::Revision;
	auto duplicate = std::find_if(
		_revisions.rbegin(),
		_revisions.rend(),
		[&](const Record &existing) {
			return existing.accountId == record.accountId
				&& existing.peerId == record.peerId
				&& existing.msgId == record.msgId;
		});
	if (duplicate != _revisions.rend()
		&& SameRevisionContent(*duplicate, record)) {
		return;
	}
	_revisions.push_back(std::move(record));
}

void Database::applyAll(std::string_view log) {
	auto reader = Reader(log);
	while (reader.remaining() >= kOpMagic.size() + 8) {
		auto magic = std::string_view();
		auto version = std::uint32_t();
		auto bodySize = std::uint32_t();
		if (!reader.raw(kOpMagic.size(), magic)
			|| magic != kOpMagic
			|| !reader.u32(version)
			|| version != kFormatVersion
			|| !reader.u32(bodySize)
			|| reader.remaining() < bodySize) {
			return;
		}
		auto body = std::string_view();
		if (!reader.raw(bodySize, body)) {
			return;
		}
		auto bodyReader = Reader(body);
		auto type = std::uint8_t();
		if (!bodyReader.u8(type)) {
			return;
		}
		auto operation = Operation();
		if (type == static_cast<std::uint8_t>(OpType::ClearDeleted)) {
			operation.type = OpType::ClearDeleted;
			if (!bodyReader.u64(operation.accountId)
				|| !bodyReader.u64(operation.peerId)
				|| !bodyReader.u32(operation.topicId)
				|| !bodyReader.atEnd()) {
				return;
			}
		} else if (type == static_cast<std::uint8_t>(
				OpType::UpsertDeleted)
			|| type == static_cast<std::uint8_t>(OpType::AddRevision)
			|| type == static_cast<std::uint8_t>(OpType::RemoveDeleted)
			|| type == static_cast<std::uint8_t>(OpType::RemoveRevision)) {
			operation.type = static_cast<OpType>(type);
			if (!ReadRecord(bodyReader, operation.record)
				|| !bodyReader.atEnd()) {
				return;
			}
		} else {
			return;
		}
		apply(std::move(operation));
	}
}

std::vector<Record> Database::deletedFor(
		std::uint64_t accountId,
		std::uint64_t peerId,
		std::uint32_t topicId) const {
	auto result = std::vector<Record>();
	for (const auto &record : _deleted) {
		if (record.accountId != accountId
			|| record.peerId != peerId
			|| (topicId && record.topicId != topicId)) {
			continue;
		}
		result.push_back(record);
	}
	std::sort(
		result.begin(),
		result.end(),
		[](const Record &a, const Record &b) {
			if (a.date != b.date) {
				return a.date < b.date;
			}
			return a.msgId < b.msgId;
		});
	return result;
}

bool Database::hasDeleted(
		std::uint64_t accountId,
		std::uint64_t peerId,
		std::uint32_t topicId) const {
	return std::any_of(
		_deleted.begin(),
		_deleted.end(),
		[&](const Record &record) {
			return record.accountId == accountId
				&& record.peerId == peerId
				&& (!topicId || record.topicId == topicId);
		});
}

std::vector<Record> Database::revisionsFor(
		std::uint64_t accountId,
		std::uint64_t peerId,
		std::uint32_t msgId) const {
	auto result = std::vector<Record>();
	for (const auto &record : _revisions) {
		if (record.accountId == accountId
			&& record.peerId == peerId
			&& record.msgId == msgId) {
			result.push_back(record);
		}
	}
	return result;
}

bool Database::hasRevisions(
		std::uint64_t accountId,
		std::uint64_t peerId,
		std::uint32_t msgId) const {
	return std::any_of(
		_revisions.begin(),
		_revisions.end(),
		[&](const Record &record) {
			return record.accountId == accountId
				&& record.peerId == peerId
				&& record.msgId == msgId;
		});
}

const std::vector<Record> &Database::deleted() const {
	return _deleted;
}

const std::vector<Record> &Database::revisions() const {
	return _revisions;
}

} // namespace Mod::MessageHistory::Logic
