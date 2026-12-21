/*
This file is part of a custom tdesktop modification.
It is kept outside the official Telegram source tree.
*/
#include "mod/storage/mod_storage.h"

#include <sqlite3.h>

#include <utility>

namespace Mod::Storage {
namespace {

constexpr auto kSchemaSql = R"SQL(
CREATE TABLE IF NOT EXISTS meta (
	key TEXT PRIMARY KEY,
	value TEXT NOT NULL
) WITHOUT ROWID;
CREATE TABLE IF NOT EXISTS config (
	key TEXT PRIMARY KEY,
	value TEXT NOT NULL
) WITHOUT ROWID;
CREATE TABLE IF NOT EXISTS auth_tokens (
	account_id INTEGER PRIMARY KEY,
	token_blob BLOB NOT NULL,
	expires_at INTEGER NOT NULL,
	updated_at INTEGER NOT NULL
);
INSERT OR IGNORE INTO meta(key, value) VALUES('schema_version', '1');
)SQL";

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
	const auto data = tdsqlite3_column_blob(statement, column);
	if (!data) {
		return {};
	}
	return std::string(
		reinterpret_cast<const char*>(data),
		std::size_t(tdsqlite3_column_bytes(statement, column)));
}

void BindText(
		tdsqlite3_stmt *statement,
		int index,
		std::string_view value) {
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

} // namespace

Database::Database(std::string path)
: _path(std::move(path)) {
}

Database::~Database() {
	close();
}

bool Database::open() {
	if (_db) {
		return true;
	}
	const auto result = tdsqlite3_open_v2(
		_path.c_str(),
		&_db,
		SQLITE_OPEN_READWRITE
			| SQLITE_OPEN_CREATE
			| SQLITE_OPEN_FULLMUTEX,
		nullptr);
	if (result != SQLITE_OK) {
		if (_db) {
			_error = tdsqlite3_errmsg(_db);
			tdsqlite3_close(_db);
			_db = nullptr;
		} else {
			_error = tdsqlite3_errstr(result);
		}
		return false;
	}
	tdsqlite3_busy_timeout(_db, 5000);
	return exec(
		"PRAGMA journal_mode=DELETE;"
		"PRAGMA synchronous=NORMAL;"
		"PRAGMA foreign_keys=ON;");
}

void Database::close() {
	if (_db) {
		tdsqlite3_close(_db);
		_db = nullptr;
	}
}

bool Database::isOpen() const {
	return _db != nullptr;
}

tdsqlite3 *Database::handle() const {
	return _db;
}

const std::string &Database::path() const {
	return _path;
}

std::string Database::lastError() const {
	if (!_error.empty()) {
		return _error;
	}
	return _db ? std::string(tdsqlite3_errmsg(_db)) : std::string();
}

bool Database::exec(std::string_view sql) {
	if (!_db) {
		_error = "database is not open";
		return false;
	}
	const auto text = std::string(sql);
	char *message = nullptr;
	const auto result = tdsqlite3_exec(
		_db,
		text.c_str(),
		nullptr,
		nullptr,
		&message);
	if (result != SQLITE_OK) {
		_error = message ? std::string(message) : lastError();
		tdsqlite3_free(message);
		return false;
	}
	_error.clear();
	return true;
}

bool Database::createSchema() {
	return exec(kSchemaSql);
}

bool Database::prepare(
		const char *sql,
		tdsqlite3_stmt **statement) const {
	if (!_db) {
		_error = "database is not open";
		return false;
	}
	const auto result = tdsqlite3_prepare_v2(_db, sql, -1, statement, nullptr);
	if (result != SQLITE_OK) {
		_error = tdsqlite3_errmsg(_db);
		return false;
	}
	return true;
}

std::optional<std::string> Database::meta(std::string_view key) const {
	auto statement = static_cast<tdsqlite3_stmt*>(nullptr);
	if (!prepare("SELECT value FROM meta WHERE key = ?1", &statement)) {
		return std::nullopt;
	}
	BindText(statement, 1, key);
	auto result = std::optional<std::string>();
	if (tdsqlite3_step(statement) == SQLITE_ROW) {
		result = ColumnText(statement, 0);
	}
	tdsqlite3_finalize(statement);
	return result;
}

bool Database::setMeta(std::string_view key, std::string_view value) {
	auto statement = static_cast<tdsqlite3_stmt*>(nullptr);
	if (!prepare(
			"INSERT INTO meta(key, value) VALUES(?1, ?2) "
			"ON CONFLICT(key) DO UPDATE SET value = excluded.value",
			&statement)) {
		return false;
	}
	BindText(statement, 1, key);
	BindText(statement, 2, value);
	const auto result = (tdsqlite3_step(statement) == SQLITE_DONE);
	if (!result) {
		_error = _db ? tdsqlite3_errmsg(_db) : "database is not open";
	}
	tdsqlite3_finalize(statement);
	return result;
}

std::optional<std::string> Database::config(std::string_view key) const {
	auto statement = static_cast<tdsqlite3_stmt*>(nullptr);
	if (!prepare("SELECT value FROM config WHERE key = ?1", &statement)) {
		return std::nullopt;
	}
	BindText(statement, 1, key);
	auto result = std::optional<std::string>();
	if (tdsqlite3_step(statement) == SQLITE_ROW) {
		result = ColumnText(statement, 0);
	}
	tdsqlite3_finalize(statement);
	return result;
}

bool Database::setConfig(std::string_view key, std::string_view value) {
	auto statement = static_cast<tdsqlite3_stmt*>(nullptr);
	if (!prepare(
			"INSERT INTO config(key, value) VALUES(?1, ?2) "
			"ON CONFLICT(key) DO UPDATE SET value = excluded.value",
			&statement)) {
		return false;
	}
	BindText(statement, 1, key);
	BindText(statement, 2, value);
	const auto result = (tdsqlite3_step(statement) == SQLITE_DONE);
	if (!result) {
		_error = _db ? tdsqlite3_errmsg(_db) : "database is not open";
	}
	tdsqlite3_finalize(statement);
	return result;
}

bool Database::removeConfig(std::string_view key) {
	auto statement = static_cast<tdsqlite3_stmt*>(nullptr);
	if (!prepare("DELETE FROM config WHERE key = ?1", &statement)) {
		return false;
	}
	BindText(statement, 1, key);
	const auto result = (tdsqlite3_step(statement) == SQLITE_DONE);
	if (!result) {
		_error = _db ? tdsqlite3_errmsg(_db) : "database is not open";
	}
	tdsqlite3_finalize(statement);
	return result;
}

std::optional<AuthToken> Database::authToken(
		std::uint64_t accountId) const {
	auto statement = static_cast<tdsqlite3_stmt*>(nullptr);
	if (!prepare(
			"SELECT token_blob, expires_at, updated_at "
			"FROM auth_tokens WHERE account_id = ?1",
			&statement)) {
		return std::nullopt;
	}
	tdsqlite3_bind_int64(
		statement,
		1,
		static_cast<tdsqlite3_int64>(accountId));
	auto result = std::optional<AuthToken>();
	if (tdsqlite3_step(statement) == SQLITE_ROW) {
		auto token = AuthToken();
		token.blob = ColumnBlob(statement, 0);
		token.expiresAt = tdsqlite3_column_int64(statement, 1);
		token.updatedAt = tdsqlite3_column_int64(statement, 2);
		result = std::move(token);
	}
	tdsqlite3_finalize(statement);
	return result;
}

bool Database::saveAuthToken(
		std::uint64_t accountId,
		std::string_view blob,
		std::int64_t expiresAt,
		std::int64_t updatedAt) {
	auto statement = static_cast<tdsqlite3_stmt*>(nullptr);
	if (!prepare(
			"INSERT INTO auth_tokens("
				"account_id, token_blob, expires_at, updated_at"
			") VALUES(?1, ?2, ?3, ?4) "
			"ON CONFLICT(account_id) DO UPDATE SET "
				"token_blob = excluded.token_blob, "
				"expires_at = excluded.expires_at, "
				"updated_at = excluded.updated_at",
			&statement)) {
		return false;
	}
	tdsqlite3_bind_int64(
		statement,
		1,
		static_cast<tdsqlite3_int64>(accountId));
	BindBlob(statement, 2, blob);
	tdsqlite3_bind_int64(statement, 3, expiresAt);
	tdsqlite3_bind_int64(statement, 4, updatedAt);
	const auto result = (tdsqlite3_step(statement) == SQLITE_DONE);
	if (!result) {
		_error = _db ? tdsqlite3_errmsg(_db) : "database is not open";
	}
	tdsqlite3_finalize(statement);
	return result;
}

bool Database::removeAuthToken(std::uint64_t accountId) {
	auto statement = static_cast<tdsqlite3_stmt*>(nullptr);
	if (!prepare(
			"DELETE FROM auth_tokens WHERE account_id = ?1",
			&statement)) {
		return false;
	}
	tdsqlite3_bind_int64(
		statement,
		1,
		static_cast<tdsqlite3_int64>(accountId));
	const auto result = (tdsqlite3_step(statement) == SQLITE_DONE);
	if (!result) {
		_error = _db ? tdsqlite3_errmsg(_db) : "database is not open";
	}
	tdsqlite3_finalize(statement);
	return result;
}

} // namespace Mod::Storage
