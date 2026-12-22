/*
This file is part of a custom tdesktop modification.
It is kept outside the official Telegram source tree.
*/
#include "mod/msghistory/mod_msg_history_store.h"

#include "mod/msghistory/mod_msg_history_storage.h"
#include "mod/storage/mod_storage.h"
#include "mod/storage/mod_storage_qt.h"

#include "core/application.h"
#include "settings.h"

#include <QtCore/QCoreApplication>
#include <QtCore/QCryptographicHash>
#include <QtCore/QDir>
#include <QtCore/QDirIterator>
#include <QtCore/QFile>
#include <QtCore/QFileInfo>
#include <QtCore/QSaveFile>
#include <QtCore/QSet>

#include <algorithm>
#include <set>

namespace Mod::MessageHistory::Store {
namespace {

using namespace Mod::Storage;

constexpr auto kLegacyHistoryMeta = "legacy_history_imported";
constexpr auto kLegacyMediaMeta = "legacy_media_imported";

[[nodiscard]] std::u16string ToU16(const QString &value) {
	const auto data = reinterpret_cast<const char16_t*>(value.utf16());
	return std::u16string(data, std::size_t(value.size()));
}

[[nodiscard]] QString FromU16(const std::u16string &value) {
	return QString(
		reinterpret_cast<const QChar*>(value.data()),
		int(value.size()));
}

[[nodiscard]] std::string ToUtf8Key(const QString &value) {
	const auto data = value.toUtf8();
	return std::string(data.constData(), std::size_t(data.size()));
}

[[nodiscard]] QString FromUtf8Key(const std::string &value) {
	return QString::fromUtf8(value.data(), int(value.size()));
}

[[nodiscard]] bool ValidRelativePath(const QString &relativePath) {
	return relativePath.startsWith(u"vibedata_files/"_q)
		&& !relativePath.contains(u".."_q)
		&& !relativePath.contains(u'\\');
}

[[nodiscard]] QString BlobDirectory() {
	return QCoreApplication::applicationDirPath()
		+ u"/deleted_blobs"_q;
}

[[nodiscard]] QString BlobFilePath(const QString &hash) {
	return BlobDirectory() + u'/' + hash;
}

[[nodiscard]] bool IsBlobHashName(const QString &name) {
	if (name.size() != 64) {
		return false;
	}
	for (const auto ch : name) {
		const auto value = ch.toLatin1();
		const auto digit = (value >= '0' && value <= '9');
		const auto lower = (value >= 'a' && value <= 'f');
		if (!digit && !lower) {
			return false;
		}
	}
	return true;
}

void PruneOrphanBlobFiles(Mod::Storage::Database &db) {
	const auto directory = BlobDirectory();
	if (!QDir(directory).exists()) {
		return;
	}
	auto used = QSet<QString>();
	for (const auto &hash : Storage::MediaHashes(db)) {
		used.insert(FromUtf8Key(hash));
	}
	const auto entries = QDir(directory).entryInfoList(
		QDir::Files | QDir::Hidden | QDir::NoDotAndDotDot);
	for (const auto &info : entries) {
		const auto name = info.fileName();
		if (IsBlobHashName(name) && !used.contains(name)) {
			QFile::remove(info.absoluteFilePath());
		}
	}
}

[[nodiscard]] bool WriteBlobFile(
		const QByteArray &bytes,
		QString *hashOut) {
	const auto hash = QString::fromLatin1(
		QCryptographicHash::hash(
			bytes,
			QCryptographicHash::Sha256).toHex());
	if (hashOut) {
		*hashOut = hash;
	}
	if (!QDir().mkpath(BlobDirectory())) {
		return false;
	}
	const auto path = BlobFilePath(hash);
	const auto info = QFileInfo(path);
	if (info.exists() && info.isFile() && info.size() == bytes.size()) {
		return true;
	}
	auto file = QSaveFile(path);
	if (!file.open(QIODevice::WriteOnly)) {
		return false;
	}
	if (file.write(bytes) != bytes.size()) {
		file.cancelWriting();
		return false;
	}
	return file.commit();
}

[[nodiscard]] bool StoreBlob(
		Mod::Storage::Database &db,
		const QString &relativePath,
		const QByteArray &data) {
	if (!ValidRelativePath(relativePath)) {
		return false;
	}
	auto hash = QString();
	if (!WriteBlobFile(data, &hash)) {
		return false;
	}
	const auto key = ToUtf8Key(relativePath);
	const auto hashKey = hash.toLatin1().toStdString();
	if (!Storage::PutMedia(
			db,
			key,
			hashKey,
			std::uint64_t(data.size()))) {
		return false;
	}
	PruneOrphanBlobFiles(db);
	return true;
}

[[nodiscard]] bool ValidateBlobFilesInternal(Mod::Storage::Database &db) {
	const auto records = Storage::MediaRecords(db);
	auto broken = std::vector<std::string>();
	for (const auto &record : records) {
		const auto hash = FromUtf8Key(record.blobHash);
		if (!IsBlobHashName(hash)) {
			broken.push_back(record.relativePath);
			continue;
		}
		const auto info = QFileInfo(BlobFilePath(hash));
		if (!info.exists()
			|| !info.isFile()
			|| std::uint64_t(std::max<qint64>(info.size(), 0))
				!= record.size) {
			broken.push_back(record.relativePath);
		}
	}
	if (broken.empty()) {
		return false;
	}
	if (!Storage::ClearBrokenMedia(db, broken)) {
		return false;
	}
	PruneOrphanBlobFiles(db);
	return true;
}

[[nodiscard]] bool MigrateLegacyMediaBlobs(Mod::Storage::Database &db) {
	if (!Storage::HasLegacyMediaBlobs(db)) {
		return true;
	}
	const auto legacy = Storage::ReadLegacyMediaBlobs(db);
	auto mappings = std::vector<Storage::MediaMapping>();
	mappings.reserve(legacy.size());
	for (const auto &blob : legacy) {
		const auto bytes = QByteArray(
			blob.data.data(),
			int(blob.data.size()));
		auto hash = QString();
		if (!WriteBlobFile(bytes, &hash)) {
			return false;
		}
		mappings.push_back(Storage::MediaMapping{
			.relativePath = blob.relativePath,
			.blobHash = hash.toLatin1().toStdString(),
			.size = blob.size,
		});
	}
	if (!Storage::ReplaceLegacyMediaTable(db, mappings)) {
		return false;
	}
	PruneOrphanBlobFiles(db);
	if (!Storage::Vacuum(db)) {
		return true;
	}
	return true;
}

[[nodiscard]] bool MetaIsSet(Mod::Storage::Database &db, const char *key) {
	const auto value = db.meta(key);
	return value && *value == "1";
}

[[nodiscard]] bool ImportLegacyHistory(Mod::Storage::Database &db) {
	if (MetaIsSet(db, kLegacyHistoryMeta)) {
		return true;
	}
	const auto path = cWorkingDir() + u"tdata/vibedata.db"_q;
	if (QFileInfo::exists(path)) {
		auto file = QFile(path);
		if (!file.open(QIODevice::ReadOnly)) {
			return false;
		}
		const auto bytes = file.readAll();
		file.close();
		auto legacy = Logic::Database();
		legacy.applyAll(std::string_view(
			bytes.constData(),
			std::size_t(bytes.size())));
		if (!Storage::ImportLegacy(db, legacy)) {
			return false;
		}
		QFile::remove(path);
	}
	return db.setMeta(kLegacyHistoryMeta, "1");
}

[[nodiscard]] bool ImportLegacyMedia(Mod::Storage::Database &db) {
	if (MetaIsSet(db, kLegacyMediaMeta)) {
		return true;
	}
	const auto directory = cWorkingDir() + u"tdata/vibedata_files"_q;
	if (QDir(directory).exists()) {
		auto iterator = QDirIterator(
			directory,
			QDir::Files | QDir::Hidden | QDir::NoSymLinks,
			QDirIterator::Subdirectories);
		const auto root = QDir(directory);
		while (iterator.hasNext()) {
			iterator.next();
			const auto info = iterator.fileInfo();
			auto file = QFile(info.absoluteFilePath());
			if (!file.open(QIODevice::ReadOnly)) {
				return false;
			}
			const auto bytes = file.readAll();
			file.close();
			const auto relative = u"vibedata_files/"_q
				+ root.relativeFilePath(info.absoluteFilePath());
			if (!StoreBlob(db, relative, bytes)) {
				return false;
			}
		}
		QDir(directory).removeRecursively();
	}
	return db.setMeta(kLegacyMediaMeta, "1");
}

[[nodiscard]] std::uint64_t ExpectedMediaSize(
		const Logic::Database &database,
		const QString &relativePath) {
	const auto target = ToU16(relativePath);
	const auto check = [&](const std::vector<Logic::Record> &records) {
		auto result = std::uint64_t();
		for (const auto &record : records) {
			if (record.media.relativePath == target) {
				result = std::max(result, record.media.size);
			}
		}
		return result;
	};
	return std::max(
		check(database.deleted()),
		check(database.revisions()));
}

struct State {
	Logic::Database database;
	bool loaded = false;

	[[nodiscard]] bool EnsureLoaded();
};

[[nodiscard]] State &Instance() {
	static auto result = new State();
	return *result;
}

[[nodiscard]] bool ReloadMirror(
		State &state,
		Mod::Storage::Database &db) {
	auto deleted = std::vector<Logic::Record>();
	auto revisions = std::vector<Logic::Record>();
	if (!Storage::LoadAll(db, deleted, revisions)) {
		return false;
	}
	state.database = Logic::Database();
	for (auto &record : deleted) {
		state.database.apply(Logic::UpsertDeletedOp(std::move(record)));
	}
	for (auto &record : revisions) {
		state.database.apply(Logic::AddRevisionOp(std::move(record)));
	}
	return true;
}

void RemoveEmptyParents(const QString &filePath) {
	const auto root = QDir(PendingMediaDirectory()).absolutePath();
	auto directory = QFileInfo(filePath).absolutePath();
	const auto rootPrefix = root + u'/';
	while (directory.startsWith(rootPrefix) && directory.size() > root.size()) {
		auto dir = QDir(directory);
		if (!dir.entryList(
				QDir::AllEntries | QDir::NoDotAndDotDot
					| QDir::Hidden).isEmpty()) {
			break;
		}
		const auto parent = QFileInfo(directory).absolutePath();
		if (!QDir().rmdir(directory)) {
			break;
		}
		directory = parent;
	}
}

void ResumePendingMediaInternal(
		Mod::Storage::Database &db,
		const Logic::Database &database) {
	const auto root = PendingMediaDirectory();
	if (!QDir(root).exists()) {
		return;
	}
	auto iterator = QDirIterator(
		root,
		QDir::Files | QDir::Hidden | QDir::NoSymLinks,
		QDirIterator::Subdirectories);
	const auto rootDir = QDir(root);
	auto imported = std::vector<QString>();
	while (iterator.hasNext()) {
		iterator.next();
		const auto info = iterator.fileInfo();
		const auto relative = rootDir.relativeFilePath(info.absoluteFilePath());
		if (!ValidRelativePath(relative)) {
			continue;
		}
		const auto expected = ExpectedMediaSize(database, relative);
		const auto size = std::uint64_t(std::max<qint64>(info.size(), 0));
		if (expected > 0 && size != expected) {
			continue;
		}
		if (size == 0) {
			continue;
		}
		auto file = QFile(info.absoluteFilePath());
		if (!file.open(QIODevice::ReadOnly)) {
			continue;
		}
		const auto bytes = file.readAll();
		file.close();
		if (StoreBlob(db, relative, bytes)) {
			imported.push_back(info.absoluteFilePath());
		}
	}
	for (const auto &path : imported) {
		QFile::remove(path);
		RemoveEmptyParents(path);
	}
}

void PruneUnreferencedMediaInternal(
		Mod::Storage::Database &db,
		const Logic::Database &database) {
	auto used = std::set<std::string>();
	const auto collect = [&](const std::vector<Logic::Record> &records) {
		for (const auto &record : records) {
			if (!record.media.relativePath.empty()) {
				used.insert(ToUtf8Key(FromU16(record.media.relativePath)));
			}
		}
	};
	collect(database.deleted());
	collect(database.revisions());
	for (const auto &key : Storage::MediaKeys(db)) {
		if (!used.contains(key)) {
			if (!Storage::RemoveMedia(db, key)) {
				continue;
			}
		}
	}
	PruneOrphanBlobFiles(db);
}

void EnsureBlobsValid() {
	auto &state = Instance();
	if (!state.EnsureLoaded()) {
		return;
	}
	auto &db = Mod::Storage::Db();
	if (ValidateBlobFilesInternal(db)) {
		if (!ReloadMirror(state, db)) {
			return;
		}
	}
}

} // namespace

bool State::EnsureLoaded() {
	if (loaded) {
		return true;
	}
	auto &db = Mod::Storage::Db();
	if (!Storage::Initialize(db)) {
		return false;
	}
	if (!MigrateLegacyMediaBlobs(db)) {
		return false;
	}
	if (!ImportLegacyHistory(db)) {
		return false;
	}
	if (!ImportLegacyMedia(db)) {
		return false;
	}
	if (ValidateBlobFilesInternal(db)) {
		// Broken media references were pruned; mirror reload picks this up.
	}
	if (!ReloadMirror(*this, db)) {
		return false;
	}
	loaded = true;
	ResumePendingMediaInternal(db, database);
	return true;
}

QString DatabasePath() {
	return Mod::Storage::DatabasePath();
}

QString PendingMediaDirectory() {
	return cWorkingDir() + u"tdata/vibegram_media_pending"_q;
}

QString BlobDirectoryPath() {
	return BlobDirectory();
}

void EnsureLoaded() {
	if (!Instance().EnsureLoaded()) {
		return;
	}
}

const Logic::Database &GetDatabase(bool validateBlobs) {
	if (validateBlobs) {
		EnsureBlobsValid();
	} else {
		EnsureLoaded();
	}
	return Instance().database;
}

void Append(Logic::Operation operation) {
	auto &state = Instance();
	if (!state.EnsureLoaded()) {
		return;
	}
	auto &db = Mod::Storage::Db();
	EnsureBlobsValid();
	auto ok = false;
	const auto type = operation.type;
	switch (type) {
	case Logic::OpType::UpsertDeleted:
		ok = Storage::UpsertDeleted(db, operation.record);
		break;
	case Logic::OpType::AddRevision:
		ok = Storage::AddRevision(db, operation.record);
		break;
	case Logic::OpType::ClearDeleted:
		ok = Storage::ClearDeleted(
			db,
			operation.accountId,
			operation.peerId,
			operation.topicId);
		break;
	case Logic::OpType::RemoveDeleted:
		ok = Storage::RemoveDeleted(db, operation.record);
		break;
	case Logic::OpType::RemoveRevision:
		ok = Storage::RemoveRevision(db, operation.record);
		break;
	}
	if (!ok) {
		return;
	}
	state.database.apply(std::move(operation));
	if (type == Logic::OpType::ClearDeleted
		|| type == Logic::OpType::RemoveDeleted
		|| type == Logic::OpType::RemoveRevision) {
		PruneUnreferencedMediaInternal(db, state.database);
	}
}

std::vector<Logic::Record> Deleted(
		std::uint64_t accountId,
		std::uint64_t peerId,
		std::uint32_t topicId) {
	EnsureBlobsValid();
	return Storage::Deleted(
		Mod::Storage::Db(),
		accountId,
		peerId,
		topicId);
}

bool HasDeleted(
		std::uint64_t accountId,
		std::uint64_t peerId,
		std::uint32_t topicId) {
	EnsureBlobsValid();
	return Storage::HasDeleted(
		Mod::Storage::Db(),
		accountId,
		peerId,
		topicId);
}

std::vector<Logic::Record> Revisions(
		std::uint64_t accountId,
		std::uint64_t peerId,
		std::uint32_t msgId) {
	EnsureBlobsValid();
	return Storage::Revisions(
		Mod::Storage::Db(),
		accountId,
		peerId,
		msgId);
}

bool HasRevisions(
		std::uint64_t accountId,
		std::uint64_t peerId,
		std::uint32_t msgId) {
	EnsureBlobsValid();
	return Storage::HasRevisions(
		Mod::Storage::Db(),
		accountId,
		peerId,
		msgId);
}

void ClearDeleted(
		std::uint64_t accountId,
		std::uint64_t peerId,
		std::uint32_t topicId) {
	Append(Logic::ClearDeletedOp(accountId, peerId, topicId));
}

void RemoveDeleted(const Logic::Record &record) {
	Append(Logic::RemoveDeletedOp(record));
}

void RemoveRevision(const Logic::Record &record) {
	Append(Logic::RemoveRevisionOp(record));
}

std::optional<std::vector<Logic::Operation>> RemoveRecordsBatch(
		const std::vector<Logic::Operation> &operations) {
	auto &state = Instance();
	if (!state.EnsureLoaded()) {
		return std::nullopt;
	}
	auto removed = Storage::RemoveHistoryBatch(Mod::Storage::Db(), operations);
	if (!removed) {
		return std::nullopt;
	}
	for (const auto &operation : *removed) {
		state.database.apply(operation);
	}
	return removed;
}

std::optional<std::uint32_t> RemoveFilesBatch(
		const std::vector<std::u16string> &paths) {
	if (!Instance().EnsureLoaded()) {
		return std::nullopt;
	}
	auto keys = std::vector<std::string>();
	keys.reserve(paths.size());
	for (const auto &path : paths) {
		const auto relative = FromU16(path);
		if (!ValidRelativePath(relative)) {
			return std::nullopt;
		}
		keys.push_back(ToUtf8Key(relative));
	}
	auto &db = Mod::Storage::Db();
	const auto removed = Storage::RemoveUnreferencedMediaBatch(db, keys);
	if (!removed) {
		return std::nullopt;
	}
	for (const auto &record : *removed) {
		// Metadata has committed. A blob may have multiple logical paths.
		// If the lookup fails, preserve the physical blob.
		const auto hash = FromUtf8Key(record.blobHash);
		if (IsBlobHashName(hash)
			&& !Storage::MediaHashReferenced(db, record.blobHash).value_or(true)) {
			QFile::remove(BlobFilePath(hash));
		}
		const auto relative = FromUtf8Key(record.relativePath);
		const auto pending = PendingMediaDirectory() + u'/' + relative;
		if (QFileInfo::exists(pending) && QFile::remove(pending)) {
			RemoveEmptyParents(pending);
		}
	}
	return std::uint32_t(removed->size());
}

std::uint64_t ReusableDatabaseBytes() {
	return Instance().EnsureLoaded()
		? Storage::ReusableDatabaseBytes(Mod::Storage::Db())
		: 0;
}

void PruneUnreferencedMedia() {
	auto &state = Instance();
	if (!state.EnsureLoaded()) {
		return;
	}
	PruneUnreferencedMediaInternal(Mod::Storage::Db(), state.database);
}

void Compact() {
	auto &state = Instance();
	if (!state.EnsureLoaded()) {
		return;
	}
	EnsureBlobsValid();
	auto &db = Mod::Storage::Db();
	PruneUnreferencedMediaInternal(db, state.database);
	if (!Storage::Vacuum(db)) {
		// Vacuum is best-effort; metadata was already updated.
	}
}

std::map<std::u16string, std::uint64_t> MediaFileSizes(bool validateBlobs) {
	if (validateBlobs) {
		EnsureBlobsValid();
	} else {
		EnsureLoaded();
	}
	auto result = std::map<std::u16string, std::uint64_t>();
	const auto sizes = Storage::MediaSizes(Mod::Storage::Db());
	for (const auto &[key, size] : sizes) {
		result.emplace(ToU16(FromUtf8Key(key)), size);
	}
	return result;
}

std::uint64_t MediaTotalBytes() {
	EnsureBlobsValid();
	return Storage::MediaTotalBytes(Mod::Storage::Db());
}

bool PutMedia(const QString &relativePath, const QByteArray &data) {
	if (!ValidRelativePath(relativePath)) {
		return false;
	}
	auto &state = Instance();
	if (!state.EnsureLoaded()) {
		return false;
	}
	EnsureBlobsValid();
	return StoreBlob(Mod::Storage::Db(), relativePath, data);
}

QByteArray MediaData(const QString &relativePath) {
	if (!ValidRelativePath(relativePath)) {
		return {};
	}
	EnsureBlobsValid();
	auto &db = Mod::Storage::Db();
	const auto key = ToUtf8Key(relativePath);
	const auto ref = Storage::GetMediaRef(db, key);
	if (!ref) {
		return {};
	}
	const auto hash = FromUtf8Key(ref->blobHash);
	if (!IsBlobHashName(hash)) {
		return {};
	}
	auto file = QFile(BlobFilePath(hash));
	if (!file.open(QIODevice::ReadOnly)) {
		if (Storage::ClearBrokenMedia(
				db,
				std::vector<std::string>{ key })) {
			const auto reloaded = ReloadMirror(Instance(), db);
			PruneOrphanBlobFiles(db);
			if (!reloaded) {
				return {};
			}
		}
		return {};
	}
	const auto bytes = file.readAll();
	file.close();
	if (std::uint64_t(bytes.size()) != ref->size) {
		if (Storage::ClearBrokenMedia(
				db,
				std::vector<std::string>{ key })) {
			const auto reloaded = ReloadMirror(Instance(), db);
			PruneOrphanBlobFiles(db);
			if (!reloaded) {
				return {};
			}
		}
		return {};
	}
	return bytes;
}

bool ImportPendingMedia(
		const QString &relativePath,
		std::uint64_t expectedSize) {
	if (!ValidRelativePath(relativePath)) {
		return false;
	}
	const auto pending = PendingMediaDirectory()
		+ u'/' + relativePath;
	const auto info = QFileInfo(pending);
	if (!info.exists() || !info.isFile() || info.size() <= 0) {
		return false;
	}
	const auto size = std::uint64_t(info.size());
	if (expectedSize > 0 && size != expectedSize) {
		return false;
	}
	if (!PutMedia(relativePath, [&] {
			auto file = QFile(pending);
			if (!file.open(QIODevice::ReadOnly)) {
				return QByteArray();
			}
			const auto bytes = file.readAll();
			file.close();
			return bytes;
		}())) {
		return false;
	}
	QFile::remove(pending);
	RemoveEmptyParents(pending);
	return true;
}

void ResumePendingMedia() {
	auto &state = Instance();
	if (!state.EnsureLoaded()) {
		return;
	}
	ResumePendingMediaInternal(Mod::Storage::Db(), state.database);
}

bool RemoveFile(const QString &relativePath) {
	if (!ValidRelativePath(relativePath)) {
		return false;
	}
	auto &state = Instance();
	if (!state.EnsureLoaded()) {
		return false;
	}
	auto &db = Mod::Storage::Db();
	const auto key = ToUtf8Key(relativePath);
	const auto removed = Storage::RemoveMedia(db, key);
	PruneOrphanBlobFiles(db);
	const auto pending = PendingMediaDirectory() + u'/' + relativePath;
	if (QFileInfo::exists(pending)) {
		QFile::remove(pending);
		RemoveEmptyParents(pending);
	}
	return removed;
}

} // namespace Mod::MessageHistory::Store
