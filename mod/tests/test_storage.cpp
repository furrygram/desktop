/*
This file is part of a custom tdesktop modification.
It is kept outside the official Telegram source tree.
*/
#include "mod/msghistory/mod_msg_history_logic.h"
#include "mod/msghistory/mod_msg_history_storage.h"
#include "mod/storage/mod_storage.h"

#include <chrono>
#include <filesystem>
#include <iostream>
#include <string>

namespace {

using namespace Mod::MessageHistory;
using namespace Mod::MessageHistory::Storage;

int Failures = 0;

void Check(bool condition, const char *expression) {
	if (!condition) {
		std::cerr << "FAIL: " << expression << '\n';
		++Failures;
	}
}

Logic::Record MakeRecord(
		std::uint32_t msgId,
		std::u16string text,
		std::uint64_t peerId = 1001,
		std::uint32_t topicId = 0) {
	auto result = Logic::Record();
	result.accountId = 42;
	result.peerId = peerId;
	result.fromId = 2002;
	result.msgId = msgId;
	result.topicId = topicId;
	result.date = 1700000000 + msgId;
	result.editDate = 1700000100 + msgId;
	result.flags = Logic::Flag::Regular
		| (msgId == 2 ? Logic::Flag::Outgoing : 0);
	result.kind = Logic::Kind::Deleted;
	result.postAuthor = u"Автор";
	result.text = std::move(text);
	result.entities.push_back(Logic::Entity{
		.type = 15,
		.offset = 0,
		.length = 2,
		.data = u"bold",
	});
	result.media.kind = Logic::MediaKind::Photo;
	result.media.storage = Logic::MediaStorage::Stored;
	result.media.id = 555 + msgId;
	result.media.accessHash = 777 + msgId;
	result.media.dcId = -2;
	result.media.fileReference = u"ref";
	result.media.sha256 = u"hash";
	result.media.fileName = u"photo.jpg";
	result.media.mimeType = u"image/jpeg";
	result.media.relativePath = u"vibedata_files/42/1001/10_1.jpg";
	result.media.size = 1234;
	result.media.duration = 5;
	result.media.width = 640;
	result.media.height = 480;
	return result;
}

} // namespace

#define CHECK(expression) Check((expression), #expression)

int main() {
	const auto unique = std::to_string(
		std::chrono::steady_clock::now().time_since_epoch().count());
	const auto path = std::filesystem::temp_directory_path()
		/ ("vibegram_storage_test_" + unique + ".db");
	const auto pathString = path.string();
	const auto cleanup = [&] {
		std::error_code error;
		std::filesystem::remove(path, error);
	};

	{
		auto db = Mod::Storage::Database(pathString);
		CHECK(db.open());
		CHECK(db.createSchema());
		CHECK(!db.config("missing").has_value());
		CHECK(db.setConfig("profileid.display_mode", "2"));
		CHECK(db.setConfig("profileid.spoiler", "1"));
		CHECK(db.config("profileid.display_mode") == "2");
		CHECK(db.setConfig("profileid.display_mode", "1"));
		CHECK(db.config("profileid.display_mode") == "1");
		CHECK(db.removeConfig("profileid.spoiler"));
		CHECK(!db.config("profileid.spoiler").has_value());
		CHECK(db.setMeta("legacy", "yes"));
		CHECK(db.meta("legacy") == "yes");
		CHECK(!db.authToken(123).has_value());
		const auto blob = std::string("\x00\x01\xFF""blob", 7);
		CHECK(db.saveAuthToken(123, blob, 2000000000, 1700000000));
		const auto token = db.authToken(123);
		CHECK(token.has_value());
		CHECK(token->blob == blob);
		CHECK(token->expiresAt == 2000000000);
		CHECK(token->updatedAt == 1700000000);
		CHECK(db.saveAuthToken(123, "new", 2000000100, 1700000001));
		CHECK(db.authToken(123)->blob == "new");
		CHECK(db.saveAuthToken(124, "other", 2000000200, 1700000002));
		CHECK(db.removeAuthToken(123));
		CHECK(!db.authToken(123).has_value());
		CHECK(db.authToken(124).has_value());

		CHECK(Initialize(db));
		const auto photoKey = std::string(
			"vibedata_files/42/1001/10_1.jpg");
		const auto videoKey = std::string(
			"vibedata_files/42/1001/11_2.mp4");
		const auto photoHashA = std::string(64, 'a');
		const auto videoHash = std::string(64, 'b');
		const auto photoHashB = std::string(64, 'c');
		CHECK(PutMedia(db, photoKey, photoHashA, 11));
		CHECK(HasMedia(db, photoKey));
		const auto photoRef = GetMediaRef(db, photoKey);
		CHECK(photoRef.has_value());
		CHECK(photoRef->blobHash == photoHashA);
		CHECK(photoRef->size == 11);
		CHECK(PutMedia(db, videoKey, videoHash, 5));
		CHECK(MediaRecords(db).size() == 2);
		CHECK(MediaHashes(db).size() == 2);
		CHECK(MediaKeys(db).size() == 2);
		const auto sizes = MediaSizes(db);
		CHECK(sizes.size() == 2);
		CHECK(sizes.at(photoKey) == 11);
		CHECK(sizes.at(videoKey) == 5);
		CHECK(MediaTotalBytes(db) == 16);
		CHECK(PutMedia(db, photoKey, photoHashB, 19));
		CHECK(GetMediaRef(db, photoKey)->size == 19);
		CHECK(GetMediaRef(db, photoKey)->blobHash == photoHashB);
		CHECK(MediaRecords(db).size() == 2);
		CHECK(RemoveMedia(db, videoKey));
		CHECK(!HasMedia(db, videoKey));
		CHECK(MediaKeys(db).size() == 1);

		CHECK(UpsertDeleted(db, MakeRecord(1, u"hello")));
		CHECK(UpsertDeleted(db, MakeRecord(2, u"world")));
		CHECK(UpsertDeleted(db, MakeRecord(3, u"topic", 1001, 7)));
		CHECK(UpsertDeleted(db, MakeRecord(4, u"other-peer", 1002, 0)));
		CHECK(UpsertDeleted(db, MakeRecord(
			1,
			u"Привет 😀 заменено")));
		CHECK(UpsertDeleted(db, MakeRecord(1, u"replaced")));

		auto allPeer = Deleted(db, 42, 1001, 0);
		CHECK(allPeer.size() == 3);
		CHECK(allPeer[0].msgId == 1);
		CHECK(allPeer[0].text == u"replaced");
		CHECK(allPeer[0].postAuthor == u"Автор");
		CHECK(allPeer[0].entities.size() == 1);
		CHECK(allPeer[0].entities[0].data == u"bold");
		CHECK(allPeer[0].media.dcId == -2);
		CHECK(allPeer[0].media.relativePath
			== u"vibedata_files/42/1001/10_1.jpg");
		CHECK(allPeer[0].media.duration == 5);
		CHECK(allPeer[0].media.width == 640);
		CHECK(allPeer[1].msgId == 2);
		CHECK(allPeer[1].flags & Logic::Flag::Outgoing);
		CHECK(allPeer[2].msgId == 3);
		auto topicOnly = Deleted(db, 42, 1001, 7);
		CHECK(topicOnly.size() == 1);
		CHECK(topicOnly[0].msgId == 3);
		CHECK(HasDeleted(db, 42, 1001, 0));
		CHECK(HasDeleted(db, 42, 1001, 7));
		CHECK(!HasDeleted(db, 42, 1001, 9));
		CHECK(!HasDeleted(db, 43, 1001, 0));
		CHECK(Deleted(db, 42, 1002, 0).size() == 1);

		CHECK(AddRevision(db, MakeRecord(1, u"v1", 1001)));
		CHECK(AddRevision(db, MakeRecord(1, u"v1", 1001)));
		CHECK(AddRevision(db, MakeRecord(1, u"v2", 1001)));
		CHECK(AddRevision(db, MakeRecord(1, u"v1", 1001)));
		auto revisions = Revisions(db, 42, 1001, 1);
		CHECK(revisions.size() == 3);
		CHECK(revisions[0].text == u"v1");
		CHECK(revisions[1].text == u"v2");
		CHECK(revisions[2].text == u"v1");
		CHECK(HasRevisions(db, 42, 1001, 1));
		CHECK(!HasRevisions(db, 42, 1001, 2));

		CHECK(RemoveRevision(db, MakeRecord(1, u"v1", 1001)));
		revisions = Revisions(db, 42, 1001, 1);
		CHECK(revisions.size() == 2);
		CHECK(revisions[0].text == u"v2");
		CHECK(revisions[1].text == u"v1");

		CHECK(RemoveDeleted(db, MakeRecord(2, u"world")));
		CHECK(!HasDeleted(db, 42, 1001, 0)
			|| Deleted(db, 42, 1001, 0).size() == 2);
		CHECK(ClearDeleted(db, 42, 1001, 7));
		CHECK(Deleted(db, 42, 1001, 7).empty());
		CHECK(Deleted(db, 42, 1001, 0).size() == 1);
		CHECK(Deleted(db, 42, 1002, 0).size() == 1);
		CHECK(ClearDeleted(db, 42, 0, 0));
		CHECK(Deleted(db, 42, 1001, 0).empty());
		CHECK(Deleted(db, 42, 1002, 0).empty());
		CHECK(Revisions(db, 42, 1001, 1).size() == 2);

		CHECK(UpsertDeleted(db, MakeRecord(20, u"caption")));
		auto mediaOnly = MakeRecord(21, u"");
		CHECK(UpsertDeleted(db, mediaOnly));
		auto revisionWithMedia = MakeRecord(20, u"rev caption", 1001);
		CHECK(AddRevision(db, revisionWithMedia));
		mediaOnly.text = u"";
		CHECK(ClearBrokenMedia(db, { photoKey }));
		CHECK(!GetMediaRef(db, photoKey).has_value());
		const auto remaining = Deleted(db, 42, 1001, 0);
		CHECK(remaining.size() == 1);
		CHECK(remaining[0].msgId == 20);
		CHECK(remaining[0].text == u"caption");
		CHECK(remaining[0].media.kind == Logic::MediaKind::None);
		CHECK(remaining[0].media.relativePath.empty());
		const auto remainingRev = Revisions(db, 42, 1001, 20);
		CHECK(remainingRev.size() == 1);
		CHECK(remainingRev[0].text == u"rev caption");
		CHECK(remainingRev[0].media.relativePath.empty());
		CHECK(PutMedia(db, photoKey, photoHashB, 19));
		CHECK(Vacuum(db));
		CHECK(ClearDeleted(db, 42, 0, 0));
	}

	{
		auto db = Mod::Storage::Database(pathString);
		CHECK(db.open());
		CHECK(db.createSchema());
		CHECK(Initialize(db));
		CHECK(db.config("profileid.display_mode") == "1");
		CHECK(db.authToken(124) && db.authToken(124)->blob == "other");
		auto revisions = Revisions(db, 42, 1001, 1);
		CHECK(revisions.size() == 2);
		CHECK(revisions[0].text == u"v2");
		CHECK(Deleted(db, 42, 1001, 0).empty());
		const auto mediaRef = GetMediaRef(
			db,
			"vibedata_files/42/1001/10_1.jpg");
		CHECK(mediaRef.has_value());
		CHECK(mediaRef->blobHash == std::string(64, 'c'));
		CHECK(mediaRef->size == 19);

		auto legacy = Logic::Database();
		auto log = std::string();
		const auto addLegacy = [&](Logic::Operation operation) {
			log += Logic::EncodeOperation(operation);
			legacy.apply(operation);
		};
		addLegacy(Logic::UpsertDeletedOp(MakeRecord(10, u"legacy")));
		addLegacy(Logic::AddRevisionOp(
			MakeRecord(10, u"legacy rev", 1001)));
		addLegacy(Logic::AddRevisionOp(
			MakeRecord(10, u"legacy rev 2", 1001)));
		CHECK(ImportLegacy(db, legacy));
		const auto imported = Deleted(db, 42, 1001, 0);
		CHECK(imported.size() == 1);
		CHECK(imported[0].msgId == 10);
		CHECK(imported[0].text == u"legacy");
		const auto importedRevisions = Revisions(db, 42, 1001, 10);
		CHECK(importedRevisions.size() == 2);
		CHECK(importedRevisions[1].text == u"legacy rev 2");
	}

	{
		const auto legacyPath = std::filesystem::temp_directory_path()
			/ ("vibegram_storage_legacy_test_" + unique + ".db");
		const auto legacyPathString = legacyPath.string();
		{
			auto legacyDb = Mod::Storage::Database(legacyPathString);
			CHECK(legacyDb.open());
			CHECK(legacyDb.createSchema());
			CHECK(legacyDb.exec(
				"DROP TABLE IF EXISTS media_files;"
				"CREATE TABLE media_files ("
					"relative_path TEXT PRIMARY KEY,"
					"data BLOB NOT NULL,"
					"size INTEGER NOT NULL"
				") WITHOUT ROWID;"
				"INSERT INTO media_files(relative_path, data, size) "
				"VALUES('vibedata_files/42/1001/10_1.jpg', "
				"X'696D6167652D6279746573', 11);"));
			CHECK(Initialize(legacyDb));
			CHECK(HasLegacyMediaBlobs(legacyDb));
			const auto old = ReadLegacyMediaBlobs(legacyDb);
			CHECK(old.size() == 1);
			CHECK(old[0].relativePath
				== "vibedata_files/42/1001/10_1.jpg");
			CHECK(old[0].data == "image-bytes");
			CHECK(old[0].size == 11);
			CHECK(ReplaceLegacyMediaTable(
				legacyDb,
				{ Storage::MediaMapping{
					.relativePath =
						"vibedata_files/42/1001/10_1.jpg",
					.blobHash = std::string(64, 'd'),
					.size = 11,
				} }));
			CHECK(!HasLegacyMediaBlobs(legacyDb));
			const auto migrated = GetMediaRef(
				legacyDb,
				"vibedata_files/42/1001/10_1.jpg");
			CHECK(migrated.has_value());
			CHECK(migrated->blobHash == std::string(64, 'd'));
			CHECK(migrated->size == 11);
		}
		std::error_code error;
		std::filesystem::remove(legacyPath, error);
	}

	// Bulk cleanup uses an isolated SQLite database, never the client profile.
	{
		const auto batchPath = std::filesystem::temp_directory_path()
			/ ("vibegram_storage_batch_test_" + unique + ".db");
		{
			auto db = Mod::Storage::Database(batchPath.string());
			CHECK(db.open());
			CHECK(db.createSchema());
			CHECK(Initialize(db));
			const auto pathA = std::string("vibedata_files/batch/a.jpg");
			const auto pathB = std::string("vibedata_files/batch/b.jpg");
			const auto hash = std::string(64, 'e');
			auto a = MakeRecord(701, std::u16string(20000, u'a'));
			a.media.relativePath = u"vibedata_files/batch/a.jpg";
			auto b = MakeRecord(702, std::u16string(20000, u'b'));
			b.media.relativePath = u"vibedata_files/batch/b.jpg";
			auto revision = MakeRecord(703, u"revision");
			revision.media.relativePath = a.media.relativePath;
			auto anotherAccount = a;
			anotherAccount.accountId = 99;
			CHECK(UpsertDeleted(db, a));
			CHECK(UpsertDeleted(db, b));
			CHECK(UpsertDeleted(db, anotherAccount));
			CHECK(AddRevision(db, revision));
			CHECK(PutMedia(db, pathA, hash, 100));
			CHECK(PutMedia(db, pathB, hash, 100));

			// A statement failure must rollback the whole chunk.
			CHECK(db.exec("CREATE TRIGGER reject_batch BEFORE DELETE ON "
				"deleted_messages WHEN OLD.msg_id = 702 BEGIN "
				"SELECT RAISE(ABORT, 'test failure'); END;"));
			CHECK(!RemoveHistoryBatch(db, {
				Logic::RemoveDeletedOp(a),
				Logic::RemoveDeletedOp(b),
			}).has_value());
			CHECK(Deleted(db, 42, 1001, 0).size() == 2);
			CHECK(db.exec("DROP TRIGGER reject_batch"));

			const auto result = RemoveHistoryBatch(db, {
				Logic::RemoveDeletedOp(a),
				Logic::RemoveDeletedOp(a), // already removed (no-op)
				Logic::RemoveDeletedOp(b),
			});
			CHECK(result && result->size() == 2);
			CHECK(Deleted(db, 42, 1001, 0).empty());
			CHECK(Deleted(db, 99, 1001, 0).size() == 1);
			CHECK(ReusableDatabaseBytes(db) > 0);

			// A shared path still referenced by a revision or a different
			// account must survive. Two paths may share one physical blob.
			const auto first = RemoveUnreferencedMediaBatch(db, { pathA, pathB });
			CHECK(first && first->size() == 1);
			CHECK(first && first->front().relativePath == pathB);
			CHECK(HasMedia(db, pathA));
			CHECK(!HasMedia(db, pathB));
			CHECK(MediaHashReferenced(db, hash) == true);
			CHECK(RemoveHistoryBatch(db, {
				Logic::RemoveDeletedOp(anotherAccount),
			}).has_value());
			const auto stillReferenced = RemoveUnreferencedMediaBatch(db, { pathA });
			CHECK(stillReferenced && stillReferenced->empty());
			CHECK(HasMedia(db, pathA));
			const auto removedRevision = RemoveHistoryBatch(db, {
				Logic::RemoveRevisionOp(revision),
			});
			CHECK(removedRevision && removedRevision->size() == 1);
			CHECK(!HasRevisions(db, 42, 1001, 703));

			// A new reference that appears after the initial plan must win.
			auto newRevision = revision;
			newRevision.text = u"arrived while cleaning";
			CHECK(AddRevision(db, newRevision));
			const auto protectedNew = RemoveUnreferencedMediaBatch(db, { pathA });
			CHECK(protectedNew && protectedNew->empty());
			CHECK(RemoveHistoryBatch(db, {
				Logic::RemoveRevisionOp(newRevision),
			}).has_value());
			const auto final = RemoveUnreferencedMediaBatch(db, { pathA });
			CHECK(final && final->size() == 1);
			CHECK(MediaHashReferenced(db, hash) == false);

			// Multiple transactions at production chunk size plus exact
			// revision matching and no-op retries.
			CHECK(db.exec("BEGIN IMMEDIATE"));
			for (auto i = std::uint32_t(0); i != 512; ++i) {
				CHECK(UpsertDeleted(db, MakeRecord(1000 + i, u"saved")));
			}
			CHECK(db.exec("COMMIT"));
			for (auto start = std::uint32_t(0); start != 512; start += 32) {
				auto operations = std::vector<Logic::Operation>();
				for (auto i = start; i != start + 32; ++i) {
					operations.push_back(Logic::RemoveDeletedOp(
						MakeRecord(1000 + i, u"saved")));
				}
				const auto removed = RemoveHistoryBatch(db, operations);
				CHECK(removed && removed->size() == 32);
			}
			CHECK(Deleted(db, 42, 1001, 0).empty());
		}
		std::error_code error;
		std::filesystem::remove(batchPath, error);
	}

	cleanup();
	if (Failures) {
		std::cerr << Failures << " failure(s)\n";
		return 1;
	}
	std::cout << "storage tests passed\n";
	return 0;
}
