/*
This file is part of a custom tdesktop modification.
It is kept outside the official Telegram source tree.
*/
#include "mod/storage/mod_storage_qt.h"

#include "core/application.h"
#include "settings.h"

#include <QtCore/QDateTime>
#include <QtCore/QDir>
#include <QtCore/QDebug>

namespace Mod::Storage {

QString DatabasePath() {
	return cWorkingDir() + u"tdata/vibegram.db"_q;
}

Database &Db() {
	static auto result = [] {
		const auto directory = cWorkingDir() + u"tdata"_q;
		QDir().mkpath(directory);
		auto database = new Database(DatabasePath().toStdString());
		if (!database->open() || !database->createSchema()) {
			qWarning(
				"VibeGram storage: cannot open '%s': %s",
				DatabasePath().toUtf8().constData(),
				database->lastError().c_str());
		}
		return database;
	}();
	return *result;
}

bool ConfigContains(const QString &key) {
	return Db().config(key.toUtf8().toStdString()).has_value();
}

std::optional<QString> ConfigGetString(const QString &key) {
	const auto value = Db().config(key.toUtf8().toStdString());
	if (!value) {
		return std::nullopt;
	}
	return QString::fromUtf8(value->data(), int(value->size()));
}

QString ConfigString(const QString &key, const QString &defaultValue) {
	const auto value = ConfigGetString(key);
	return value ? *value : defaultValue;
}

bool ConfigBool(const QString &key, bool defaultValue) {
	const auto value = ConfigGetString(key);
	if (!value) {
		return defaultValue;
	}
	const auto text = value->trimmed();
	return (text == u"1"_q)
		|| (text.compare(u"true"_q, Qt::CaseInsensitive) == 0);
}

qint64 ConfigInt(const QString &key, qint64 defaultValue) {
	const auto value = ConfigGetString(key);
	if (!value) {
		return defaultValue;
	}
	auto ok = false;
	const auto result = value->trimmed().toLongLong(&ok);
	return ok ? result : defaultValue;
}

bool ConfigSet(const QString &key, const QString &value) {
	const auto k = key.toUtf8().toStdString();
	const auto v = value.toUtf8().toStdString();
	return Db().setConfig(k, v);
}

bool ConfigSet(const QString &key, bool value) {
	return ConfigSet(key, value ? u"1"_q : u"0"_q);
}

bool ConfigSet(const QString &key, qint64 value) {
	return ConfigSet(key, QString::number(value));
}

bool ConfigRemove(const QString &key) {
	return Db().removeConfig(key.toUtf8().toStdString());
}

std::optional<QByteArray> AuthBlob(
		std::uint64_t accountId,
		qint64 *expiresAt) {
	const auto token = Db().authToken(accountId);
	if (!token) {
		return std::nullopt;
	}
	if (expiresAt) {
		*expiresAt = qint64(token->expiresAt);
	}
	return QByteArray::fromStdString(token->blob);
}

bool SetAuthBlob(
		std::uint64_t accountId,
		const QByteArray &blob,
		qint64 expiresAt) {
	const auto now = QDateTime::currentSecsSinceEpoch();
	return Db().saveAuthToken(
		accountId,
		std::string_view(blob.constData(), std::size_t(blob.size())),
		qint64(expiresAt),
		qint64(now));
}

bool RemoveAuthBlob(std::uint64_t accountId) {
	return Db().removeAuthToken(accountId);
}

} // namespace Mod::Storage
