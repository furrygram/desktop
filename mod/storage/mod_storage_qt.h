/*
This file is part of a custom tdesktop modification.
It is kept outside the official Telegram source tree.
*/
#pragma once

#include "mod/storage/mod_storage.h"

#include <QtCore/QByteArray>
#include <QtCore/QString>

#include <optional>

namespace Mod::Storage {

[[nodiscard]] QString DatabasePath();
[[nodiscard]] Database &Db();

[[nodiscard]] bool ConfigContains(const QString &key);
[[nodiscard]] std::optional<QString> ConfigGetString(const QString &key);
[[nodiscard]] QString ConfigString(
	const QString &key,
	const QString &defaultValue = {});
[[nodiscard]] bool ConfigBool(
	const QString &key,
	bool defaultValue = false);
[[nodiscard]] qint64 ConfigInt(
	const QString &key,
	qint64 defaultValue = 0);
[[nodiscard]] bool ConfigSet(const QString &key, const QString &value);
[[nodiscard]] bool ConfigSet(const QString &key, bool value);
[[nodiscard]] bool ConfigSet(const QString &key, qint64 value);
[[nodiscard]] bool ConfigRemove(const QString &key);

[[nodiscard]] std::optional<QByteArray> AuthBlob(
	std::uint64_t accountId,
	qint64 *expiresAt = nullptr);
[[nodiscard]] bool SetAuthBlob(
	std::uint64_t accountId,
	const QByteArray &blob,
	qint64 expiresAt);
[[nodiscard]] bool RemoveAuthBlob(std::uint64_t accountId);

} // namespace Mod::Storage
