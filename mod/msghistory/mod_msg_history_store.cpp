/*
This file is part of a custom tdesktop modification.
It is kept outside the official Telegram source tree.
*/
#include "mod/msghistory/mod_msg_history_store.h"

#include "core/application.h"
#include "settings.h"

#include <QtCore/QDir>
#include <QtCore/QFile>
#include <QtCore/QFileInfo>

namespace Mod::MessageHistory::Store {
namespace {

class State final {
public:
	State() {
		_loaded = Load();
	}

	void EnsureLoaded() {
		if (!_loaded) {
			_loaded = Load();
		}
	}

	bool Load() {
		const auto path = DatabasePath();
		QDir().mkpath(QFileInfo(path).absolutePath());
		auto file = QFile(path);
		if (file.open(QIODevice::ReadOnly)) {
			const auto bytes = file.readAll();
			_database.applyAll(std::string_view(
				bytes.constData(),
				std::size_t(bytes.size())));
			file.close();
		}
		return true;
	}

	bool Append(const Logic::Operation &operation) {
		EnsureLoaded();
		const auto path = DatabasePath();
		QDir().mkpath(QFileInfo(path).absolutePath());
		auto file = QFile(path);
		if (!file.open(QIODevice::WriteOnly | QIODevice::Append)) {
			return false;
		}
		const auto encoded = Logic::EncodeOperation(operation);
		const auto written = (file.write(
			encoded.data(),
			qint64(encoded.size())) == qint64(encoded.size()));
		file.flush();
		return written;
	}

	Logic::Database _database;

private:
	bool _loaded = false;
};

[[nodiscard]] State &Instance() {
	static auto result = new State();
	return *result;
}

} // namespace

QString DatabasePath() {
	return cWorkingDir() + u"tdata/vibedata.db"_q;
}

QString MediaDirectory() {
	return cWorkingDir() + u"tdata/vibedata_files"_q;
}

void EnsureLoaded() {
	Instance().EnsureLoaded();
}

const Logic::Database &GetDatabase() {
	EnsureLoaded();
	return Instance()._database;
}

void Append(Logic::Operation operation) {
	auto &state = Instance();
	state.Append(operation);
	state._database.apply(std::move(operation));
}

std::vector<Logic::Record> Deleted(
		std::uint64_t accountId,
		std::uint64_t peerId,
		std::uint32_t topicId) {
	EnsureLoaded();
	return GetDatabase().deletedFor(accountId, peerId, topicId);
}

bool HasDeleted(
		std::uint64_t accountId,
		std::uint64_t peerId,
		std::uint32_t topicId) {
	EnsureLoaded();
	return GetDatabase().hasDeleted(accountId, peerId, topicId);
}

std::vector<Logic::Record> Revisions(
		std::uint64_t accountId,
		std::uint64_t peerId,
		std::uint32_t msgId) {
	EnsureLoaded();
	return GetDatabase().revisionsFor(accountId, peerId, msgId);
}

bool HasRevisions(
		std::uint64_t accountId,
		std::uint64_t peerId,
		std::uint32_t msgId) {
	EnsureLoaded();
	return GetDatabase().hasRevisions(accountId, peerId, msgId);
}

void ClearDeleted(
		std::uint64_t accountId,
		std::uint64_t peerId,
		std::uint32_t topicId) {
	Append(Logic::ClearDeletedOp(accountId, peerId, topicId));
}

} // namespace Mod::MessageHistory::Store
