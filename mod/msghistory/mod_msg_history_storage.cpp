/*
This file is part of a custom tdesktop modification.
It is kept outside the official Telegram source tree.
*/
#include "mod/msghistory/mod_msg_history_storage.h"

#include "mod/storage/mod_storage.h"

#include <sqlite3.h>

#include <algorithm>
#include <cstring>

namespace Mod::MessageHistory::Storage {
namespace {

constexpr auto kRecordColumns = "account_id, peer_id, topic_id, msg_id, "
	"from_id, reply_peer_id, grouped_id, reply_msg_id, reply_top_id, "
	"date, edit_date, flags, post_author, text, entities, "
	"media_kind, media_storage, media_id, media_access_hash, media_dc_id, "
	"media_file_reference, media_sha256, media_file_name, media_mime_type, "
	"media_relative_path, media_size, media_duration, media_width, "
	"media_height";

constexpr auto kRecordPlaceholders = "?1, ?2, ?3, ?4, ?5, ?6, ?7, ?8, ?9, "
	"?10, ?11, ?12, ?13, ?14, ?15, ?16, ?17, ?18, ?19, ?20, "
	"?21, ?22, ?23, ?24, ?25, ?26, ?27, ?28, ?29";

constexpr auto kSchemaSql = R"SQL(
CREATE TABLE IF NOT EXISTS deleted_messages (
	account_id INTEGER NOT NULL,
	peer_id INTEGER NOT NULL,
	topic_id INTEGER NOT NULL DEFAULT 0,
	msg_id INTEGER NOT NULL,
	from_id INTEGER NOT NULL DEFAULT 0,
	reply_peer_id INTEGER NOT NULL DEFAULT 0,
	grouped_id INTEGER NOT NULL DEFAULT 0,
	reply_msg_id INTEGER NOT NULL DEFAULT 0,
	reply_top_id INTEGER NOT NULL DEFAULT 0,
	date INTEGER NOT NULL DEFAULT 0,
	edit_date INTEGER NOT NULL DEFAULT 0,
	flags INTEGER NOT NULL DEFAULT 0,
	post_author TEXT NOT NULL,
	text TEXT NOT NULL,
	entities BLOB NOT NULL,
	media_kind INTEGER NOT NULL DEFAULT 0,
	media_storage INTEGER NOT NULL DEFAULT 0,
	media_id INTEGER NOT NULL DEFAULT 0,
	media_access_hash INTEGER NOT NULL DEFAULT 0,
	media_dc_id INTEGER NOT NULL DEFAULT 0,
	media_file_reference TEXT NOT NULL,
	media_sha256 TEXT NOT NULL,
	media_file_name TEXT NOT NULL,
	media_mime_type TEXT NOT NULL,
	media_relative_path TEXT NOT NULL,
	media_size INTEGER NOT NULL DEFAULT 0,
	media_duration INTEGER NOT NULL DEFAULT 0,
	media_width INTEGER NOT NULL DEFAULT 0,
	media_height INTEGER NOT NULL DEFAULT 0,
	PRIMARY KEY (account_id, peer_id, msg_id)
) WITHOUT ROWID;
CREATE TABLE IF NOT EXISTS message_revisions (
	revision_id INTEGER PRIMARY KEY AUTOINCREMENT,
	account_id INTEGER NOT NULL,
	peer_id INTEGER NOT NULL,
	topic_id INTEGER NOT NULL DEFAULT 0,
	msg_id INTEGER NOT NULL,
	from_id INTEGER NOT NULL DEFAULT 0,
	reply_peer_id INTEGER NOT NULL DEFAULT 0,
	grouped_id INTEGER NOT NULL DEFAULT 0,
	reply_msg_id INTEGER NOT NULL DEFAULT 0,
	reply_top_id INTEGER NOT NULL DEFAULT 0,
	date INTEGER NOT NULL DEFAULT 0,
	edit_date INTEGER NOT NULL DEFAULT 0,
	flags INTEGER NOT NULL DEFAULT 0,
	post_author TEXT NOT NULL,
	text TEXT NOT NULL,
	entities BLOB NOT NULL,
	media_kind INTEGER NOT NULL DEFAULT 0,
	media_storage INTEGER NOT NULL DEFAULT 0,
	media_id INTEGER NOT NULL DEFAULT 0,
	media_access_hash INTEGER NOT NULL DEFAULT 0,
	media_dc_id INTEGER NOT NULL DEFAULT 0,
	media_file_reference TEXT NOT NULL,
	media_sha256 TEXT NOT NULL,
	media_file_name TEXT NOT NULL,
	media_mime_type TEXT NOT NULL,
	media_relative_path TEXT NOT NULL,
	media_size INTEGER NOT NULL DEFAULT 0,
	media_duration INTEGER NOT NULL DEFAULT 0,
	media_width INTEGER NOT NULL DEFAULT 0,
	media_height INTEGER NOT NULL DEFAULT 0
);
CREATE INDEX IF NOT EXISTS idx_deleted_topic
	ON deleted_messages(account_id, peer_id, topic_id, date, msg_id);
CREATE INDEX IF NOT EXISTS idx_deleted_date
	ON deleted_messages(account_id, peer_id, date, msg_id);
CREATE INDEX IF NOT EXISTS idx_revisions_msg
	ON message_revisions(account_id, peer_id, msg_id, revision_id);
CREATE INDEX IF NOT EXISTS idx_deleted_media_path
	ON deleted_messages(media_relative_path);
CREATE INDEX IF NOT EXISTS idx_revisions_media_path
	ON message_revisions(media_relative_path);
CREATE TABLE IF NOT EXISTS media_files (
	relative_path TEXT PRIMARY KEY,
	blob_hash TEXT NOT NULL,
	size INTEGER NOT NULL
) WITHOUT ROWID;
INSERT OR IGNORE INTO meta(key, value) VALUES('history_schema_version', '1');
)SQL";

struct Statement {
	tdsqlite3_stmt *ptr = nullptr;

	Statement() = default;
	Statement(const Statement &) = delete;
	Statement &operator=(const Statement &) = delete;
	~Statement() {
		if (ptr) {
			tdsqlite3_finalize(ptr);
		}
	}
};

[[nodiscard]] bool Prepare(
		Mod::Storage::Database &db,
		const char *sql,
		Statement &statement) {
	return db.handle()
		&& tdsqlite3_prepare_v2(
			db.handle(),
			sql,
			-1,
			&statement.ptr,
			nullptr) == SQLITE_OK;
}

void BindU64(tdsqlite3_stmt *statement, int index, std::uint64_t value) {
	tdsqlite3_bind_int64(
		statement,
		index,
		static_cast<tdsqlite3_int64>(value));
}

void BindU32(tdsqlite3_stmt *statement, int index, std::uint32_t value) {
	tdsqlite3_bind_int64(
		statement,
		index,
		static_cast<tdsqlite3_int64>(value));
}

void BindI32(tdsqlite3_stmt *statement, int index, std::int32_t value) {
	tdsqlite3_bind_int64(
		statement,
		index,
		static_cast<tdsqlite3_int64>(value));
}

void BindText(
		tdsqlite3_stmt *statement,
		int index,
		const std::string &value) {
	tdsqlite3_bind_text(
		statement,
		index,
		value.data(),
		int(value.size()),
		SQLITE_TRANSIENT);
}

void BindBlob(
		tdsqlite3_stmt *statement,
		int index,
		std::string_view value) {
	tdsqlite3_bind_blob(
		statement,
		index,
		value.data(),
		int(value.size()),
		SQLITE_TRANSIENT);
}

[[nodiscard]] std::string ColumnText(
		tdsqlite3_stmt *statement,
		int column) {
	const auto data = tdsqlite3_column_text(statement, column);
	if (!data) {
		return {};
	}
	return std::string(
		reinterpret_cast<const char*>(data),
		std::size_t(tdsqlite3_column_bytes(statement, column)));
}

[[nodiscard]] std::string ColumnBlob(
		tdsqlite3_stmt *statement,
		int column) {
	const auto data = static_cast<const char*>(
		tdsqlite3_column_blob(statement, column));
	if (!data) {
		return {};
	}
	return std::string(
		data,
		std::size_t(tdsqlite3_column_bytes(statement, column)));
}

[[nodiscard]] std::uint64_t ReadU64(
		tdsqlite3_stmt *statement,
		int column) {
	return static_cast<std::uint64_t>(
		tdsqlite3_column_int64(statement, column));
}

[[nodiscard]] std::uint32_t ReadU32(
		tdsqlite3_stmt *statement,
		int column) {
	return static_cast<std::uint32_t>(
		tdsqlite3_column_int64(statement, column));
}

[[nodiscard]] std::int32_t ReadI32(
		tdsqlite3_stmt *statement,
		int column) {
	return static_cast<std::int32_t>(
		tdsqlite3_column_int64(statement, column));
}

[[nodiscard]] std::string Utf8FromU16(const std::u16string &value) {
	auto result = std::string();
	result.reserve(value.size());
	for (auto i = std::size_t(); i != value.size(); ++i) {
		auto code = std::uint32_t(value[i]);
		if (code >= 0xD800
			&& code <= 0xDBFF
			&& i + 1 < value.size()) {
			const auto low = std::uint32_t(value[i + 1]);
			if (low >= 0xDC00 && low <= 0xDFFF) {
				code = 0x10000
					+ ((code - 0xD800) << 10)
					+ (low - 0xDC00);
				++i;
			}
		}
		if (code <= 0x7F) {
			result.push_back(static_cast<char>(code));
		} else if (code <= 0x7FF) {
			result.push_back(static_cast<char>(0xC0 | (code >> 6)));
			result.push_back(static_cast<char>(0x80 | (code & 0x3F)));
		} else if (code <= 0xFFFF) {
			result.push_back(static_cast<char>(0xE0 | (code >> 12)));
			result.push_back(static_cast<char>(
				0x80 | ((code >> 6) & 0x3F)));
			result.push_back(static_cast<char>(0x80 | (code & 0x3F)));
		} else {
			result.push_back(static_cast<char>(0xF0 | (code >> 18)));
			result.push_back(static_cast<char>(
				0x80 | ((code >> 12) & 0x3F)));
			result.push_back(static_cast<char>(
				0x80 | ((code >> 6) & 0x3F)));
			result.push_back(static_cast<char>(0x80 | (code & 0x3F)));
		}
	}
	return result;
}

[[nodiscard]] std::u16string U16FromUtf8(const std::string &value) {
	auto result = std::u16string();
	result.reserve(value.size());
	auto i = std::size_t();
	const auto size = value.size();
	const auto byte = [&](std::size_t index) -> std::uint32_t {
		return static_cast<std::uint8_t>(value[index]);
	};
	while (i < size) {
		const auto first = byte(i++);
		auto code = std::uint32_t();
		if (first < 0x80) {
			code = first;
		} else if ((first & 0xE0) == 0xC0 && i < size) {
			code = ((first & 0x1F) << 6) | (byte(i++) & 0x3F);
		} else if ((first & 0xF0) == 0xE0 && i + 1 < size) {
			code = ((first & 0x0F) << 12)
				| ((byte(i) & 0x3F) << 6)
				| (byte(i + 1) & 0x3F);
			i += 2;
		} else if ((first & 0xF8) == 0xF0 && i + 2 < size) {
			code = ((first & 0x07) << 18)
				| ((byte(i) & 0x3F) << 12)
				| ((byte(i + 1) & 0x3F) << 6)
				| (byte(i + 2) & 0x3F);
			i += 3;
		} else {
			code = 0xFFFD;
		}
		if (code <= 0xFFFF) {
			result.push_back(static_cast<char16_t>(code));
		} else {
			code -= 0x10000;
			result.push_back(static_cast<char16_t>(
				0xD800 + (code >> 10)));
			result.push_back(static_cast<char16_t>(
				0xDC00 + (code & 0x3FF)));
		}
	}
	return result;
}

void AppendU32(std::string &out, std::uint32_t value) {
	for (auto i = 0; i != 4; ++i) {
		out.push_back(static_cast<char>((value >> (i * 8)) & 0xFF));
	}
}

[[nodiscard]] bool ReadU32(
		const char *data,
		std::size_t size,
		std::size_t &offset,
		std::uint32_t &value) {
	if (offset > size || size - offset < 4) {
		return false;
	}
	value = 0;
	for (auto i = 0; i != 4; ++i) {
		value |= std::uint32_t(
			static_cast<std::uint8_t>(data[offset++])) << (i * 8);
	}
	return true;
}

[[nodiscard]] std::string EncodeEntities(
		const std::vector<Logic::Entity> &entities) {
	auto result = std::string();
	AppendU32(result, static_cast<std::uint32_t>(entities.size()));
	for (const auto &entity : entities) {
		result.push_back(static_cast<char>(entity.type));
		AppendU32(result, static_cast<std::uint32_t>(entity.offset));
		AppendU32(result, static_cast<std::uint32_t>(entity.length));
		AppendU32(
			result,
			static_cast<std::uint32_t>(entity.data.size()));
		for (const auto unit : entity.data) {
			const auto value = static_cast<std::uint16_t>(unit);
			result.push_back(static_cast<char>(value & 0xFF));
			result.push_back(static_cast<char>((value >> 8) & 0xFF));
		}
	}
	return result;
}

[[nodiscard]] std::vector<Logic::Entity> DecodeEntities(
		const std::string &data) {
	auto result = std::vector<Logic::Entity>();
	auto offset = std::size_t();
	auto count = std::uint32_t();
	if (!ReadU32(data.data(), data.size(), offset, count)
		|| count > 100000) {
		return result;
	}
	result.reserve(count);
	for (std::uint32_t i = 0; i != count; ++i) {
		if (offset >= data.size()) {
			return {};
		}
		auto entity = Logic::Entity();
		entity.type = static_cast<std::uint8_t>(data[offset++]);
		auto rawOffset = std::uint32_t();
		auto rawLength = std::uint32_t();
		auto units = std::uint32_t();
		if (!ReadU32(data.data(), data.size(), offset, rawOffset)
			|| !ReadU32(data.data(), data.size(), offset, rawLength)
			|| !ReadU32(data.data(), data.size(), offset, units)
			|| units > 16 * 1024 * 1024
			|| data.size() - offset < std::size_t(units) * 2) {
			return {};
		}
		entity.offset = static_cast<std::int32_t>(rawOffset);
		entity.length = static_cast<std::int32_t>(rawLength);
		entity.data.resize(units);
		for (std::uint32_t j = 0; j != units; ++j) {
			const auto low = static_cast<std::uint8_t>(
				data[offset++]);
			const auto high = static_cast<std::uint8_t>(
				data[offset++]);
			entity.data[j] = static_cast<char16_t>(
				low | (high << 8));
		}
		result.push_back(std::move(entity));
	}
	return result;
}

void BindRecord(tdsqlite3_stmt *statement, const Logic::Record &record) {
	auto index = 1;
	BindU64(statement, index++, record.accountId);
	BindU64(statement, index++, record.peerId);
	BindU32(statement, index++, record.topicId);
	BindU32(statement, index++, record.msgId);
	BindU64(statement, index++, record.fromId);
	BindU64(statement, index++, record.replyPeerId);
	BindU64(statement, index++, record.groupedId);
	BindU32(statement, index++, record.replyMsgId);
	BindU32(statement, index++, record.replyTopId);
	BindU32(statement, index++, record.date);
	BindU32(statement, index++, record.editDate);
	BindU32(statement, index++, record.flags);
	BindText(statement, index++, Utf8FromU16(record.postAuthor));
	BindText(statement, index++, Utf8FromU16(record.text));
	const auto entities = EncodeEntities(record.entities);
	BindBlob(statement, index++, entities);
	BindU32(
		statement,
		index++,
		static_cast<std::uint32_t>(record.media.kind));
	BindU32(
		statement,
		index++,
		static_cast<std::uint32_t>(record.media.storage));
	BindU64(statement, index++, record.media.id);
	BindU64(statement, index++, record.media.accessHash);
	BindI32(statement, index++, record.media.dcId);
	BindText(
		statement,
		index++,
		Utf8FromU16(record.media.fileReference));
	BindText(statement, index++, Utf8FromU16(record.media.sha256));
	BindText(statement, index++, Utf8FromU16(record.media.fileName));
	BindText(statement, index++, Utf8FromU16(record.media.mimeType));
	BindText(
		statement,
		index++,
		Utf8FromU16(record.media.relativePath));
	BindU64(statement, index++, record.media.size);
	BindU32(statement, index++, record.media.duration);
	BindU32(statement, index++, record.media.width);
	BindU32(statement, index++, record.media.height);
}

[[nodiscard]] Logic::Record ReadRecord(
		tdsqlite3_stmt *statement,
		int offset,
		Logic::Kind kind) {
	auto record = Logic::Record();
	record.kind = kind;
	record.accountId = ReadU64(statement, offset + 0);
	record.peerId = ReadU64(statement, offset + 1);
	record.topicId = ReadU32(statement, offset + 2);
	record.msgId = ReadU32(statement, offset + 3);
	record.fromId = ReadU64(statement, offset + 4);
	record.replyPeerId = ReadU64(statement, offset + 5);
	record.groupedId = ReadU64(statement, offset + 6);
	record.replyMsgId = ReadU32(statement, offset + 7);
	record.replyTopId = ReadU32(statement, offset + 8);
	record.date = ReadU32(statement, offset + 9);
	record.editDate = ReadU32(statement, offset + 10);
	record.flags = ReadU32(statement, offset + 11);
	record.postAuthor = U16FromUtf8(
		ColumnText(statement, offset + 12));
	record.text = U16FromUtf8(ColumnText(statement, offset + 13));
	record.entities = DecodeEntities(
		ColumnBlob(statement, offset + 14));
	record.media.kind = static_cast<Logic::MediaKind>(
		ReadU32(statement, offset + 15));
	record.media.storage = static_cast<Logic::MediaStorage>(
		ReadU32(statement, offset + 16));
	record.media.id = ReadU64(statement, offset + 17);
	record.media.accessHash = ReadU64(statement, offset + 18);
	record.media.dcId = ReadI32(statement, offset + 19);
	record.media.fileReference = U16FromUtf8(
		ColumnText(statement, offset + 20));
	record.media.sha256 = U16FromUtf8(
		ColumnText(statement, offset + 21));
	record.media.fileName = U16FromUtf8(
		ColumnText(statement, offset + 22));
	record.media.mimeType = U16FromUtf8(
		ColumnText(statement, offset + 23));
	record.media.relativePath = U16FromUtf8(
		ColumnText(statement, offset + 24));
	record.media.size = ReadU64(statement, offset + 25);
	record.media.duration = ReadU32(statement, offset + 26);
	record.media.width = ReadU32(statement, offset + 27);
	record.media.height = ReadU32(statement, offset + 28);
	return record;
}

[[nodiscard]] bool InsertRevision(
		Mod::Storage::Database &db,
		const Logic::Record &record) {
	auto statement = Statement();
	const auto sql = std::string("INSERT INTO message_revisions(")
		+ kRecordColumns
		+ ") VALUES("
		+ kRecordPlaceholders
		+ ")";
	if (!Prepare(db, sql.c_str(), statement)) {
		return false;
	}
	BindRecord(statement.ptr, record);
	return tdsqlite3_step(statement.ptr) == SQLITE_DONE;
}

} // namespace

bool HasColumn(
		Mod::Storage::Database &db,
		const char *table,
		const char *column) {
	const auto sql = std::string("PRAGMA table_info(") + table + ")";
	auto statement = Statement();
	if (!db.handle()
		|| tdsqlite3_prepare_v2(
			db.handle(),
			sql.c_str(),
			-1,
			&statement.ptr,
			nullptr) != SQLITE_OK) {
		return false;
	}
	while (tdsqlite3_step(statement.ptr) == SQLITE_ROW) {
		if (ColumnText(statement.ptr, 1) == column) {
			return true;
		}
	}
	return false;
}

bool Initialize(Mod::Storage::Database &db) {
	if (!db.isOpen() || !db.exec(kSchemaSql)) {
		return false;
	}
	if (HasColumn(db, "media_files", "blob_hash")) {
		return db.exec(
			"CREATE INDEX IF NOT EXISTS idx_media_files_hash "
			"ON media_files(blob_hash)");
	}
	return true;
}

bool ImportLegacy(
		Mod::Storage::Database &db,
		const Logic::Database &legacy) {
	if (!Initialize(db) || !db.exec("BEGIN IMMEDIATE")) {
		return false;
	}
	for (const auto &record : legacy.deleted()) {
		if (!UpsertDeleted(db, record)) {
			if (!db.exec("ROLLBACK")) {
				return false;
			}
			return false;
		}
	}
	for (const auto &record : legacy.revisions()) {
		if (!AddRevision(db, record)) {
			if (!db.exec("ROLLBACK")) {
				return false;
			}
			return false;
		}
	}
	return db.exec("COMMIT");
}

bool UpsertDeleted(
		Mod::Storage::Database &db,
		const Logic::Record &record) {
	auto statement = Statement();
	const auto sql = std::string("INSERT INTO deleted_messages(")
		+ kRecordColumns
		+ ") VALUES("
		+ kRecordPlaceholders
		+ ") ON CONFLICT(account_id, peer_id, msg_id) DO UPDATE SET "
		"topic_id = excluded.topic_id, "
		"from_id = excluded.from_id, "
		"reply_peer_id = excluded.reply_peer_id, "
		"grouped_id = excluded.grouped_id, "
		"reply_msg_id = excluded.reply_msg_id, "
		"reply_top_id = excluded.reply_top_id, "
		"date = excluded.date, "
		"edit_date = excluded.edit_date, "
		"flags = excluded.flags, "
		"post_author = excluded.post_author, "
		"text = excluded.text, "
		"entities = excluded.entities, "
		"media_kind = excluded.media_kind, "
		"media_storage = excluded.media_storage, "
		"media_id = excluded.media_id, "
		"media_access_hash = excluded.media_access_hash, "
		"media_dc_id = excluded.media_dc_id, "
		"media_file_reference = excluded.media_file_reference, "
		"media_sha256 = excluded.media_sha256, "
		"media_file_name = excluded.media_file_name, "
		"media_mime_type = excluded.media_mime_type, "
		"media_relative_path = excluded.media_relative_path, "
		"media_size = excluded.media_size, "
		"media_duration = excluded.media_duration, "
		"media_width = excluded.media_width, "
		"media_height = excluded.media_height";
	if (!Prepare(db, sql.c_str(), statement)) {
		return false;
	}
	BindRecord(statement.ptr, record);
	return tdsqlite3_step(statement.ptr) == SQLITE_DONE;
}

bool AddRevision(
		Mod::Storage::Database &db,
		const Logic::Record &record) {
	auto last = Statement();
	const auto select = std::string("SELECT ")
		+ kRecordColumns
		+ " FROM message_revisions "
		"WHERE account_id = ?1 AND peer_id = ?2 AND msg_id = ?3 "
		"ORDER BY revision_id DESC LIMIT 1";
	if (!Prepare(db, select.c_str(), last)) {
		return false;
	}
	BindU64(last.ptr, 1, record.accountId);
	BindU64(last.ptr, 2, record.peerId);
	BindU32(last.ptr, 3, record.msgId);
	const auto step = tdsqlite3_step(last.ptr);
	if (step == SQLITE_ROW) {
		const auto existing = ReadRecord(
			last.ptr,
			0,
			Logic::Kind::Revision);
		if (Logic::SameRevisionContent(existing, record)) {
			return true;
		}
	} else if (step != SQLITE_DONE) {
		return false;
	}
	return InsertRevision(db, record);
}

bool ClearDeleted(
		Mod::Storage::Database &db,
		std::uint64_t accountId,
		std::uint64_t peerId,
		std::uint32_t topicId) {
	auto sql = std::string(
		"DELETE FROM deleted_messages WHERE account_id = ?1");
	auto index = 2;
	auto bindPeer = false;
	auto bindTopic = false;
	if (peerId != 0) {
		sql += " AND peer_id = ?" + std::to_string(index++);
		bindPeer = true;
	}
	if (topicId != 0) {
		sql += " AND topic_id = ?" + std::to_string(index++);
		bindTopic = true;
	}
	auto statement = Statement();
	if (!Prepare(db, sql.c_str(), statement)) {
		return false;
	}
	BindU64(statement.ptr, 1, accountId);
	if (bindPeer) {
		BindU64(statement.ptr, 2, peerId);
	}
	if (bindTopic) {
		BindU32(statement.ptr, bindPeer ? 3 : 2, topicId);
	}
	return tdsqlite3_step(statement.ptr) == SQLITE_DONE;
}

bool RemoveDeleted(
		Mod::Storage::Database &db,
		const Logic::Record &record,
		bool *removed) {
	if (removed) {
		*removed = false;
	}
	auto statement = Statement();
	if (!Prepare(
			db,
			"DELETE FROM deleted_messages "
			"WHERE account_id = ?1 AND peer_id = ?2 AND msg_id = ?3",
			statement)) {
		return false;
	}
	BindU64(statement.ptr, 1, record.accountId);
	BindU64(statement.ptr, 2, record.peerId);
	BindU32(statement.ptr, 3, record.msgId);
	if (tdsqlite3_step(statement.ptr) != SQLITE_DONE) {
		return false;
	}
	if (removed) {
		*removed = (tdsqlite3_changes(db.handle()) > 0);
	}
	return true;
}

bool RemoveRevision(
		Mod::Storage::Database &db,
		const Logic::Record &record,
		bool *removed) {
	if (removed) {
		*removed = false;
	}
	auto statement = Statement();
	const auto select = std::string("SELECT revision_id, ")
		+ kRecordColumns
		+ " FROM message_revisions "
		"WHERE account_id = ?1 AND peer_id = ?2 AND msg_id = ?3 "
		"ORDER BY revision_id ASC";
	if (!Prepare(db, select.c_str(), statement)) {
		return false;
	}
	BindU64(statement.ptr, 1, record.accountId);
	BindU64(statement.ptr, 2, record.peerId);
	BindU32(statement.ptr, 3, record.msgId);
	auto step = SQLITE_DONE;
	while ((step = tdsqlite3_step(statement.ptr)) == SQLITE_ROW) {
		const auto id = tdsqlite3_column_int64(statement.ptr, 0);
		const auto candidate = ReadRecord(
			statement.ptr,
			1,
			Logic::Kind::Revision);
		if (!Logic::SameRevisionRecord(candidate, record)) {
			continue;
		}
		auto remove = Statement();
		if (!Prepare(
				db,
				"DELETE FROM message_revisions WHERE revision_id = ?1",
				remove)) {
			return false;
		}
		tdsqlite3_bind_int64(remove.ptr, 1, id);
		if (tdsqlite3_step(remove.ptr) != SQLITE_DONE) {
			return false;
		}
		if (removed) {
			*removed = (tdsqlite3_changes(db.handle()) > 0);
		}
		return true;
	}
	return step == SQLITE_DONE;
}

std::optional<std::vector<Logic::Operation>> RemoveHistoryBatch(
		Mod::Storage::Database &db,
		const std::vector<Logic::Operation> &operations) {
	auto result = std::vector<Logic::Operation>();
	if (operations.empty()) {
		return result;
	}
	if (!db.exec("BEGIN IMMEDIATE")) {
		return std::nullopt;
	}
	result.reserve(operations.size());
	for (const auto &operation : operations) {
		auto removed = false;
		const auto ok = (operation.type == Logic::OpType::RemoveDeleted)
			? RemoveDeleted(db, operation.record, &removed)
			: (operation.type == Logic::OpType::RemoveRevision)
			? RemoveRevision(db, operation.record, &removed)
			: false;
		if (!ok) {
			(void)db.exec("ROLLBACK");
			return std::nullopt;
		}
		if (removed) {
			result.push_back(operation);
		}
	}
	if (!db.exec("COMMIT")) {
		(void)db.exec("ROLLBACK");
		return std::nullopt;
	}
	return result;
}

std::vector<Logic::Record> Deleted(
		Mod::Storage::Database &db,
		std::uint64_t accountId,
		std::uint64_t peerId,
		std::uint32_t topicId) {
	auto result = std::vector<Logic::Record>();
	auto statement = Statement();
	const auto sql = std::string("SELECT ")
		+ kRecordColumns
		+ " FROM deleted_messages "
		"WHERE account_id = ?1 AND peer_id = ?2 "
		"AND (?3 = 0 OR topic_id = ?3) "
		"ORDER BY date ASC, msg_id ASC";
	if (!Prepare(db, sql.c_str(), statement)) {
		return result;
	}
	BindU64(statement.ptr, 1, accountId);
	BindU64(statement.ptr, 2, peerId);
	BindU32(statement.ptr, 3, topicId);
	while (tdsqlite3_step(statement.ptr) == SQLITE_ROW) {
		result.push_back(ReadRecord(
			statement.ptr,
			0,
			Logic::Kind::Deleted));
	}
	return result;
}

bool HasDeleted(
		Mod::Storage::Database &db,
		std::uint64_t accountId,
		std::uint64_t peerId,
		std::uint32_t topicId) {
	auto statement = Statement();
	if (!Prepare(
			db,
			"SELECT 1 FROM deleted_messages "
			"WHERE account_id = ?1 AND peer_id = ?2 "
			"AND (?3 = 0 OR topic_id = ?3) LIMIT 1",
			statement)) {
		return false;
	}
	BindU64(statement.ptr, 1, accountId);
	BindU64(statement.ptr, 2, peerId);
	BindU32(statement.ptr, 3, topicId);
	return tdsqlite3_step(statement.ptr) == SQLITE_ROW;
}

std::vector<Logic::Record> Revisions(
		Mod::Storage::Database &db,
		std::uint64_t accountId,
		std::uint64_t peerId,
		std::uint32_t msgId) {
	auto result = std::vector<Logic::Record>();
	auto statement = Statement();
	const auto sql = std::string("SELECT ")
		+ kRecordColumns
		+ " FROM message_revisions "
		"WHERE account_id = ?1 AND peer_id = ?2 AND msg_id = ?3 "
		"ORDER BY revision_id ASC";
	if (!Prepare(db, sql.c_str(), statement)) {
		return result;
	}
	BindU64(statement.ptr, 1, accountId);
	BindU64(statement.ptr, 2, peerId);
	BindU32(statement.ptr, 3, msgId);
	while (tdsqlite3_step(statement.ptr) == SQLITE_ROW) {
		result.push_back(ReadRecord(
			statement.ptr,
			0,
			Logic::Kind::Revision));
	}
	return result;
}

bool HasRevisions(
		Mod::Storage::Database &db,
		std::uint64_t accountId,
		std::uint64_t peerId,
		std::uint32_t msgId) {
	auto statement = Statement();
	if (!Prepare(
			db,
			"SELECT 1 FROM message_revisions "
			"WHERE account_id = ?1 AND peer_id = ?2 AND msg_id = ?3 "
			"LIMIT 1",
			statement)) {
		return false;
	}
	BindU64(statement.ptr, 1, accountId);
	BindU64(statement.ptr, 2, peerId);
	BindU32(statement.ptr, 3, msgId);
	return tdsqlite3_step(statement.ptr) == SQLITE_ROW;
}

bool LoadAll(
		Mod::Storage::Database &db,
		std::vector<Logic::Record> &deleted,
		std::vector<Logic::Record> &revisions) {
	deleted.clear();
	revisions.clear();
	auto deletedStmt = Statement();
	const auto deletedSql = std::string("SELECT ")
		+ kRecordColumns
		+ " FROM deleted_messages "
		"ORDER BY account_id, peer_id, date, msg_id";
	if (!Prepare(db, deletedSql.c_str(), deletedStmt)) {
		return false;
	}
	while (tdsqlite3_step(deletedStmt.ptr) == SQLITE_ROW) {
		deleted.push_back(ReadRecord(
			deletedStmt.ptr,
			0,
			Logic::Kind::Deleted));
	}
	auto revisionsStmt = Statement();
	const auto revisionsSql = std::string("SELECT ")
		+ kRecordColumns
		+ " FROM message_revisions ORDER BY revision_id ASC";
	if (!Prepare(db, revisionsSql.c_str(), revisionsStmt)) {
		return false;
	}
	while (tdsqlite3_step(revisionsStmt.ptr) == SQLITE_ROW) {
		revisions.push_back(ReadRecord(
			revisionsStmt.ptr,
			0,
			Logic::Kind::Revision));
	}
	return true;
}

bool PutMedia(
		Mod::Storage::Database &db,
		std::string_view relativePath,
		std::string_view blobHash,
		std::uint64_t size) {
	auto statement = Statement();
	if (!Prepare(
			db,
			"INSERT INTO media_files(relative_path, blob_hash, size) "
			"VALUES(?1, ?2, ?3) "
			"ON CONFLICT(relative_path) DO UPDATE SET "
			"blob_hash = excluded.blob_hash, size = excluded.size",
			statement)) {
		return false;
	}
	tdsqlite3_bind_text(
		statement.ptr,
		1,
		relativePath.data(),
		int(relativePath.size()),
		SQLITE_TRANSIENT);
	tdsqlite3_bind_text(
		statement.ptr,
		2,
		blobHash.data(),
		int(blobHash.size()),
		SQLITE_TRANSIENT);
	BindU64(statement.ptr, 3, size);
	return tdsqlite3_step(statement.ptr) == SQLITE_DONE;
}

std::optional<MediaRef> GetMediaRef(
		Mod::Storage::Database &db,
		std::string_view relativePath) {
	auto statement = Statement();
	if (!Prepare(
			db,
			"SELECT blob_hash, size FROM media_files "
			"WHERE relative_path = ?1",
			statement)) {
		return std::nullopt;
	}
	tdsqlite3_bind_text(
		statement.ptr,
		1,
		relativePath.data(),
		int(relativePath.size()),
		SQLITE_TRANSIENT);
	if (tdsqlite3_step(statement.ptr) != SQLITE_ROW) {
		return std::nullopt;
	}
	auto result = MediaRef();
	result.blobHash = ColumnText(statement.ptr, 0);
	result.size = ReadU64(statement.ptr, 1);
	return result;
}

bool HasMedia(
		Mod::Storage::Database &db,
		std::string_view relativePath) {
	auto statement = Statement();
	if (!Prepare(
			db,
			"SELECT 1 FROM media_files WHERE relative_path = ?1 LIMIT 1",
			statement)) {
		return false;
	}
	tdsqlite3_bind_text(
		statement.ptr,
		1,
		relativePath.data(),
		int(relativePath.size()),
		SQLITE_TRANSIENT);
	return tdsqlite3_step(statement.ptr) == SQLITE_ROW;
}

bool RemoveMedia(
		Mod::Storage::Database &db,
		std::string_view relativePath) {
	auto statement = Statement();
	if (!Prepare(
			db,
			"DELETE FROM media_files WHERE relative_path = ?1",
			statement)) {
		return false;
	}
	tdsqlite3_bind_text(
		statement.ptr,
		1,
		relativePath.data(),
		int(relativePath.size()),
		SQLITE_TRANSIENT);
	return tdsqlite3_step(statement.ptr) == SQLITE_DONE;
}

std::optional<std::vector<MediaRecord>> RemoveUnreferencedMediaBatch(
		Mod::Storage::Database &db,
		const std::vector<std::string> &relativePaths) {
	auto result = std::vector<MediaRecord>();
	if (relativePaths.empty()) {
		return result;
	}
	if (!db.exec("BEGIN IMMEDIATE")) {
		return std::nullopt;
	}
	const auto rollback = [&]() -> std::optional<std::vector<MediaRecord>> {
		(void)db.exec("ROLLBACK");
		return std::nullopt;
	};
	for (const auto &path : relativePaths) {
		auto record = std::optional<MediaRecord>();
		{
			auto statement = Statement();
			if (!Prepare(db,
					"SELECT blob_hash, size FROM media_files "
					"WHERE relative_path = ?1 "
					"AND NOT EXISTS (SELECT 1 FROM deleted_messages "
					"WHERE media_relative_path = ?1) "
					"AND NOT EXISTS (SELECT 1 FROM message_revisions "
					"WHERE media_relative_path = ?1)",
					statement)) {
				return rollback();
			}
			BindText(statement.ptr, 1, path);
			const auto step = tdsqlite3_step(statement.ptr);
			if (step == SQLITE_ROW) {
				record = MediaRecord{
					.relativePath = path,
					.blobHash = ColumnText(statement.ptr, 0),
					.size = ReadU64(statement.ptr, 1),
				};
			} else if (step != SQLITE_DONE) {
				return rollback();
			}
		}
		if (!record) {
			continue;
		}
		if (!RemoveMedia(db, path)) {
			return rollback();
		}
		result.push_back(std::move(*record));
	}
	if (!db.exec("COMMIT")) {
		return rollback();
	}
	return result;
}

std::optional<bool> MediaHashReferenced(
		Mod::Storage::Database &db,
		std::string_view blobHash) {
	auto statement = Statement();
	if (!Prepare(db,
			"SELECT 1 FROM media_files WHERE blob_hash = ?1 LIMIT 1",
			statement)) {
		return std::nullopt;
	}
	BindText(statement.ptr, 1, std::string(blobHash));
	const auto step = tdsqlite3_step(statement.ptr);
	if (step == SQLITE_ROW) {
		return true;
	} else if (step == SQLITE_DONE) {
		return false;
	}
	return std::nullopt;
}

std::uint64_t ReusableDatabaseBytes(Mod::Storage::Database &db) {
	const auto read = [&](const char *sql) {
		auto statement = Statement();
		if (!Prepare(db, sql, statement)
			|| tdsqlite3_step(statement.ptr) != SQLITE_ROW) {
			return std::uint64_t(0);
		}
		return ReadU64(statement.ptr, 0);
	};
	return read("PRAGMA freelist_count") * read("PRAGMA page_size");
}

std::vector<std::string> MediaKeys(Mod::Storage::Database &db) {
	auto result = std::vector<std::string>();
	auto statement = Statement();
	if (!Prepare(
			db,
			"SELECT relative_path FROM media_files ORDER BY relative_path",
			statement)) {
		return result;
	}
	while (tdsqlite3_step(statement.ptr) == SQLITE_ROW) {
		result.push_back(ColumnText(statement.ptr, 0));
	}
	return result;
}

std::vector<std::string> MediaHashes(Mod::Storage::Database &db) {
	auto result = std::vector<std::string>();
	auto statement = Statement();
	if (!Prepare(
			db,
			"SELECT DISTINCT blob_hash FROM media_files ORDER BY blob_hash",
			statement)) {
		return result;
	}
	while (tdsqlite3_step(statement.ptr) == SQLITE_ROW) {
		result.push_back(ColumnText(statement.ptr, 0));
	}
	return result;
}

std::vector<MediaRecord> MediaRecords(Mod::Storage::Database &db) {
	auto result = std::vector<MediaRecord>();
	auto statement = Statement();
	if (!Prepare(
			db,
			"SELECT relative_path, blob_hash, size FROM media_files "
			"ORDER BY relative_path",
			statement)) {
		return result;
	}
	while (tdsqlite3_step(statement.ptr) == SQLITE_ROW) {
		result.push_back(MediaRecord{
			.relativePath = ColumnText(statement.ptr, 0),
			.blobHash = ColumnText(statement.ptr, 1),
			.size = ReadU64(statement.ptr, 2),
		});
	}
	return result;
}

std::map<std::string, std::uint64_t> MediaSizes(
		Mod::Storage::Database &db) {
	auto result = std::map<std::string, std::uint64_t>();
	auto statement = Statement();
	if (!Prepare(
			db,
			"SELECT relative_path, size FROM media_files "
			"ORDER BY relative_path",
			statement)) {
		return result;
	}
	while (tdsqlite3_step(statement.ptr) == SQLITE_ROW) {
		result.emplace(
			ColumnText(statement.ptr, 0),
			ReadU64(statement.ptr, 1));
	}
	return result;
}

std::uint64_t MediaTotalBytes(Mod::Storage::Database &db) {
	auto statement = Statement();
	if (!Prepare(
			db,
			"SELECT COALESCE(SUM(size), 0) FROM media_files",
			statement)) {
		return 0;
	}
	if (tdsqlite3_step(statement.ptr) != SQLITE_ROW) {
		return 0;
	}
	return ReadU64(statement.ptr, 0);
}

bool HasLegacyMediaBlobs(Mod::Storage::Database &db) {
	return HasColumn(db, "media_files", "data")
		&& !HasColumn(db, "media_files", "blob_hash");
}

std::vector<LegacyMediaBlob> ReadLegacyMediaBlobs(
		Mod::Storage::Database &db) {
	auto result = std::vector<LegacyMediaBlob>();
	auto statement = Statement();
	if (!Prepare(
			db,
			"SELECT relative_path, data, size FROM media_files "
			"ORDER BY relative_path",
			statement)) {
		return result;
	}
	while (tdsqlite3_step(statement.ptr) == SQLITE_ROW) {
		result.push_back(LegacyMediaBlob{
			.relativePath = ColumnText(statement.ptr, 0),
			.data = ColumnBlob(statement.ptr, 1),
			.size = ReadU64(statement.ptr, 2),
		});
	}
	return result;
}

bool ReplaceLegacyMediaTable(
		Mod::Storage::Database &db,
		const std::vector<MediaMapping> &mappings) {
	if (!db.exec("BEGIN IMMEDIATE")) {
		return false;
	}
	if (!db.exec(
			"DROP TABLE media_files;"
			"CREATE TABLE media_files ("
				"relative_path TEXT PRIMARY KEY,"
				"blob_hash TEXT NOT NULL,"
				"size INTEGER NOT NULL"
			") WITHOUT ROWID;"
			"CREATE INDEX idx_media_files_hash "
				"ON media_files(blob_hash);")) {
		if (!db.exec("ROLLBACK")) {
			return false;
		}
		return false;
	}
	for (const auto &mapping : mappings) {
		if (!PutMedia(
				db,
				mapping.relativePath,
				mapping.blobHash,
				mapping.size)) {
			if (!db.exec("ROLLBACK")) {
				return false;
			}
			return false;
		}
	}
	return db.exec("COMMIT");
}

bool ClearBrokenMedia(
		Mod::Storage::Database &db,
		const std::vector<std::string> &relativePaths) {
	if (relativePaths.empty()) {
		return true;
	}
	if (!db.exec("BEGIN IMMEDIATE")) {
		return false;
	}
	const auto clearTable = [&](const char *table) -> bool {
		const auto deleteSql = std::string("DELETE FROM ")
			+ table
			+ " WHERE media_relative_path = ?1 AND text = ''";
		const auto updateSql = std::string("UPDATE ")
			+ table
			+ " SET media_kind = 0, media_storage = 0, media_id = 0, "
			"media_access_hash = 0, media_dc_id = 0, "
			"media_file_reference = '', media_sha256 = '', "
			"media_file_name = '', media_mime_type = '', "
			"media_relative_path = '', media_size = 0, "
			"media_duration = 0, media_width = 0, media_height = 0 "
			"WHERE media_relative_path = ?1";
		for (const auto &path : relativePaths) {
			for (const auto &sql : { deleteSql, updateSql }) {
				auto statement = Statement();
				if (!Prepare(db, sql.c_str(), statement)) {
					return false;
				}
				tdsqlite3_bind_text(
					statement.ptr,
					1,
					path.data(),
					int(path.size()),
					SQLITE_TRANSIENT);
				if (tdsqlite3_step(statement.ptr) != SQLITE_DONE) {
					return false;
				}
			}
		}
		return true;
	};
	if (!clearTable("deleted_messages")
		|| !clearTable("message_revisions")) {
		if (!db.exec("ROLLBACK")) {
			return false;
		}
		return false;
	}
	for (const auto &path : relativePaths) {
		if (!RemoveMedia(db, path)) {
			if (!db.exec("ROLLBACK")) {
				return false;
			}
			return false;
		}
	}
	return db.exec("COMMIT");
}

bool Vacuum(Mod::Storage::Database &db) {
	return db.exec("VACUUM");
}

} // namespace Mod::MessageHistory::Storage
