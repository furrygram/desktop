/*
This file is part of a custom tdesktop modification.
It is kept outside the official Telegram source tree.
*/
#include "mod/msghistory/mod_msg_history_logic.h"

#include <iostream>
#include <string>

namespace {

using namespace Mod::MessageHistory::Logic;

int Failures = 0;

void Check(bool condition, const char *expression) {
	if (!condition) {
		std::cerr << "FAIL: " << expression << '\n';
		++Failures;
	}
}

Record MakeRecord(
		std::uint32_t msgId,
		std::u16string text,
		Kind kind = Kind::Deleted) {
	auto result = Record();
	result.accountId = 42;
	result.peerId = 1001;
	result.fromId = 2002;
	result.msgId = msgId;
	result.date = 1700000000 + msgId;
	result.editDate = 1700000100 + msgId;
	result.flags = Flag::Regular | (msgId == 2 ? Flag::Outgoing : 0);
	result.kind = kind;
	result.postAuthor = u"Author";
	result.text = std::move(text);
	result.entities.push_back(Entity{
		.type = 15,
		.offset = 0,
		.length = 2,
		.data = u"bold",
	});
	result.media.kind = MediaKind::Photo;
	result.media.storage = MediaStorage::Pending;
	result.media.id = 555 + msgId;
	result.media.accessHash = 777 + msgId;
	result.media.dcId = 2;
	result.media.fileReference = u"ref";
	result.media.fileName = u"photo.jpg";
	result.media.mimeType = u"image/jpeg";
	result.media.size = 1234;
	return result;
}

} // namespace

#define CHECK(expression) Check((expression), #expression)

int main() {
	auto db = Database();
	auto log = std::string();

	auto add = [&](Operation operation) {
		const auto encoded = EncodeOperation(operation);
		log += encoded;
		db.apply(std::move(operation));
	};

	add(UpsertDeletedOp(MakeRecord(1, u"hello")));
	add(UpsertDeletedOp(MakeRecord(2, u"world")));
	add(UpsertDeletedOp(MakeRecord(1, u"replaced")));

	CHECK(db.deleted().size() == 2);
	auto deleted = db.deletedFor(42, 1001, 0);
	CHECK(deleted.size() == 2);
	CHECK(deleted[0].msgId == 1);
	CHECK(deleted[0].text == u"replaced");
	CHECK(deleted[1].msgId == 2);
	CHECK(deleted[1].flags & Flag::Outgoing);
	CHECK(db.hasDeleted(42, 1001, 0));
	CHECK(!db.hasDeleted(43, 1001, 0));

	add(AddRevisionOp(MakeRecord(1, u"v1", Kind::Revision)));
	add(AddRevisionOp(MakeRecord(1, u"v1", Kind::Revision)));
	add(AddRevisionOp(MakeRecord(1, u"v2", Kind::Revision)));

	auto revisions = db.revisionsFor(42, 1001, 1);
	CHECK(revisions.size() == 2);
	CHECK(revisions[0].text == u"v1");
	CHECK(revisions[1].text == u"v2");
	CHECK(db.hasRevisions(42, 1001, 1));
	CHECK(!db.hasRevisions(42, 1001, 2));

	auto loaded = Database();
	loaded.applyAll(log);
	CHECK(loaded.deleted().size() == 2);
	CHECK(loaded.revisions().size() == 2);
	CHECK(loaded.deletedFor(42, 1001, 0)[0].text == u"replaced");
	CHECK(loaded.deletedFor(42, 1001, 0)[1].media.id == 557);
	CHECK(loaded.deletedFor(42, 1001, 0)[1].media.fileReference == u"ref");
	CHECK(loaded.revisionsFor(42, 1001, 1)[1].text == u"v2");

	// A truncated trailing record is ignored without destroying earlier data.
	auto truncated = log.substr(0, log.size() - 5);
	auto partial = Database();
	partial.applyAll(truncated);
	CHECK(partial.deleted().size() == 2);
	CHECK(partial.revisions().size() == 1);

	add(ClearDeletedOp(42, 1001, 0));
	CHECK(db.deleted().empty());
	CHECK(db.revisions().size() == 2);
	CHECK(!db.hasDeleted(42, 1001, 0));

	auto reloaded = Database();
	reloaded.applyAll(log);
	CHECK(reloaded.deleted().empty());
	CHECK(reloaded.revisions().size() == 2);

	// Removal operations append to the log and update the live database.
	auto removalLog = std::string();
	auto removalDb = Database();
	auto applyRemoval = [&](Operation operation) {
		removalLog += EncodeOperation(operation);
		removalDb.apply(std::move(operation));
	};
	applyRemoval(UpsertDeletedOp(MakeRecord(5, u"deleted")));
	applyRemoval(AddRevisionOp(MakeRecord(5, u"rev1", Kind::Revision)));
	applyRemoval(AddRevisionOp(MakeRecord(5, u"rev2", Kind::Revision)));
	applyRemoval(RemoveDeletedOp(MakeRecord(5, u"deleted")));
	applyRemoval(RemoveRevisionOp(MakeRecord(5, u"rev1", Kind::Revision)));
	CHECK(removalDb.deleted().empty());
	CHECK(removalDb.revisions().size() == 1);
	CHECK(removalDb.revisions()[0].text == u"rev2");

	auto removalReloaded = Database();
	removalReloaded.applyAll(removalLog);
	CHECK(removalReloaded.deleted().empty());
	CHECK(removalReloaded.revisions().size() == 1);
	CHECK(removalReloaded.revisions()[0].text == u"rev2");

	removalDb.apply(RemoveRevisionOp(MakeRecord(5, u"rev2", Kind::Revision)));
	CHECK(removalDb.revisions().empty());

	if (Failures) {
		std::cerr << Failures << " failure(s)\n";
		return 1;
	}
	std::cout << "message history logic tests passed\n";
	return 0;
}
