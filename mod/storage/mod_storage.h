/*
This file is part of a custom tdesktop modification.
It is kept outside the official Telegram source tree.
*/
#pragma once

#include <cstdint>
#include <optional>
#include <string>
#include <string_view>

struct tdsqlite3;
struct tdsqlite3_stmt;

namespace Mod::Storage {

struct AuthToken {
	std::string blob;
	std::int64_t expiresAt = 0;
	std::int64_t updatedAt = 0;
};

class Database final {
public:
	explicit Database(std::string path);
	~Database();

	Database(const Database &) = delete;
	Database &operator=(const Database &) = delete;

	[[nodiscard]] bool open();
	void close();
	[[nodiscard]] bool isOpen() const;
	[[nodiscard]] tdsqlite3 *handle() const;
	[[nodiscard]] const std::string &path() const;
	[[nodiscard]] std::string lastError() const;

	[[nodiscard]] bool exec(std::string_view sql);
	[[nodiscard]] bool createSchema();

	[[nodiscard]] std::optional<std::string> meta(std::string_view key) const;
	[[nodiscard]] bool setMeta(
		std::string_view key,
		std::string_view value);

	[[nodiscard]] std::optional<std::string> config(
		std::string_view key) const;
	[[nodiscard]] bool setConfig(
		std::string_view key,
		std::string_view value);
	[[nodiscard]] bool removeConfig(std::string_view key);

	[[nodiscard]] std::optional<AuthToken> authToken(
		std::uint64_t accountId) const;
	[[nodiscard]] bool saveAuthToken(
		std::uint64_t accountId,
		std::string_view blob,
		std::int64_t expiresAt,
		std::int64_t updatedAt);
	[[nodiscard]] bool removeAuthToken(std::uint64_t accountId);

private:
	[[nodiscard]] bool prepare(
		const char *sql,
		tdsqlite3_stmt **statement) const;

	std::string _path;
	tdsqlite3 *_db = nullptr;
	mutable std::string _error;
};

} // namespace Mod::Storage
