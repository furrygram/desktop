/*
This file is part of a custom tdesktop modification.
It is kept outside the official Telegram source tree.
*/
#include "mod/msghistorycleanup/mod_history_cleanup_logic.h"

#include <iostream>
#include <string>

namespace {

using namespace Mod::MessageHistoryCleanup::Logic;
using History::Kind;
using History::MediaKind;
using History::Record;

int Failures = 0;

void Check(bool condition, const char *expression) {
	if (!condition) {
		std::cerr << "FAIL: " << expression << '\n';
		++Failures;
	}
}

Record Make(
		std::uint32_t msgId,
		MediaKind kind,
		std::u16string text = u"",
		std::u16string path = u"") {
	auto result = Record();
	result.accountId = 42;
	result.peerId = 1001;
	result.fromId = 2002;
	result.msgId = msgId;
	result.date = 1700000000 + msgId;
	result.editDate = 1700000500 + msgId;
	result.flags = History::Flag::Regular;
	result.text = std::move(text);
	result.media.kind = kind;
	result.media.storage = path.empty()
		? History::MediaStorage::None
		: History::MediaStorage::Stored;
	result.media.relativePath = std::move(path);
	result.media.size = 100 + msgId;
	return result;
}

} // namespace

#define CHECK(expression) Check((expression), #expression)

int main() {
	CHECK(CategoryFor(Make(1, MediaKind::Photo)) == Category::Photos);
	CHECK(CategoryFor(Make(2, MediaKind::Video)) == Category::Videos);
	CHECK(CategoryFor(Make(3, MediaKind::VideoMessage))
		== Category::VideoMessages);
	CHECK(CategoryFor(Make(4, MediaKind::Voice)) == Category::Voice);
	CHECK(CategoryFor(Make(5, MediaKind::File)) == Category::Files);
	CHECK(CategoryFor(Make(6, MediaKind::Gif)) == Category::Gif);
	CHECK(CategoryFor(Make(7, MediaKind::Sticker)) == Category::Stickers);
	CHECK(CategoryFor(Make(8, MediaKind::Audio)) == Category::Audio);
	CHECK(CategoryFor(Make(9, MediaKind::None)) == Category::Other);

	const auto photoPath = std::u16string(u"vibedata_files/42/1/10_1.jpg");
	const auto videoPath = std::u16string(u"vibedata_files/42/1/11_2.mp4");
	const auto orphanPath = std::u16string(u"vibedata_files/42/1/orphan.bin");

	auto deleted = std::vector<Record>();
	deleted.push_back(Make(10, MediaKind::Photo, u"old photo", photoPath));
	deleted.push_back(Make(11, MediaKind::Video, u"video", videoPath));
	deleted.back().kind = Kind::Deleted;

	auto revisions = std::vector<Record>();
	revisions.push_back(Make(10, MediaKind::Photo, u"photo v1", photoPath));
	revisions.back().kind = Kind::Revision;
	revisions.push_back(Make(20, MediaKind::None, u"plain text"));
	revisions.back().kind = Kind::Revision;

	auto files = std::map<std::u16string, std::uint64_t>();
	files.emplace(photoPath, 5000);
	files.emplace(videoPath, 7000);
	files.emplace(orphanPath, 300);

	const auto databaseFileBytes = std::uint64_t(2048);
	const auto usage = BuildUsage(
		deleted,
		revisions,
		files,
		databaseFileBytes);

	CHECK(usage.items.size() == 4);
	CHECK(usage.orphanFiles.size() == 1);
	CHECK(usage.orphanFiles[0].path == orphanPath);
	CHECK(usage.orphanFiles[0].size == 300);
	CHECK(usage.fileBytes == 5000 + 7000 + 300);
	CHECK(usage.databaseBytes == databaseFileBytes);

	const auto photos = usage.categories[
		static_cast<std::size_t>(Category::Photos)];
	const auto videos = usage.categories[
		static_cast<std::size_t>(Category::Videos)];
	const auto others = usage.categories[
		static_cast<std::size_t>(Category::Other)];
	CHECK(photos.records == 2);
	CHECK(photos.files == 1);
	CHECK(photos.fileBytes == 5000);
	CHECK(videos.records == 1);
	CHECK(videos.fileBytes == 7000);
	CHECK(others.records == 1);
	CHECK(others.files == 1);
	CHECK(others.fileBytes == 300);

	auto totalCategories = std::uint64_t();
	for (const auto &category : usage.categories) {
		totalCategories += category.totalBytes;
	}
	CHECK(totalCategories == usage.totalBytes);
	CHECK(usage.totalBytes == usage.databaseBytes + usage.fileBytes);

	// Unselect the deleted photo: the revision keeps the shared photo file.
	auto selected = std::vector<bool>(usage.items.size(), true);
	auto deletedPhotoIndex = std::size_t();
	auto revisionPhotoIndex = std::size_t();
	auto deletedVideoIndex = std::size_t();
	auto revisionTextIndex = std::size_t();
	for (auto i = std::size_t(); i != usage.items.size(); ++i) {
		const auto &item = usage.items[i];
		if (item.record.kind == Kind::Deleted
			&& item.category == Category::Photos) {
			deletedPhotoIndex = i;
		} else if (item.record.kind == Kind::Revision
			&& item.category == Category::Photos) {
			revisionPhotoIndex = i;
		} else if (item.record.kind == Kind::Deleted
			&& item.category == Category::Videos) {
			deletedVideoIndex = i;
		} else if (item.category == Category::Other) {
			revisionTextIndex = i;
		}
	}
	selected[deletedPhotoIndex] = false;
	CHECK(SelectedCount(usage, selected) == 3);
	CHECK(SelectedBytes(usage, selected) > 0);

	auto plan = BuildDeletionPlan(usage, selected);
	CHECK(plan.removeDeleted.size() == 1);
	CHECK(plan.removeDeleted[0].msgId == 11);
	CHECK(plan.removeRevisions.size() == 2);
	CHECK(plan.removeFiles.size() == 2); // orphan + video, shared photo kept
	CHECK(std::find(
		plan.removeFiles.begin(),
		plan.removeFiles.end(),
		photoPath) == plan.removeFiles.end());
	CHECK(std::find(
		plan.removeFiles.begin(),
		plan.removeFiles.end(),
		videoPath) != plan.removeFiles.end());
	CHECK(std::find(
		plan.removeFiles.begin(),
		plan.removeFiles.end(),
		orphanPath) != plan.removeFiles.end());

	// Both photo records selected, video unselected: shared photo is removed,
	// kept video file stays.
	selected.assign(usage.items.size(), true);
	selected[deletedVideoIndex] = false;
	selected[revisionTextIndex] = false;
	plan = BuildDeletionPlan(usage, selected);
	CHECK(plan.removeDeleted.size() == 1);
	CHECK(plan.removeRevisions.size() == 1);
	CHECK(plan.removeFiles.size() == 2);
	CHECK(std::find(
		plan.removeFiles.begin(),
		plan.removeFiles.end(),
		photoPath) != plan.removeFiles.end());
	CHECK(std::find(
		plan.removeFiles.begin(),
		plan.removeFiles.end(),
		videoPath) == plan.removeFiles.end());
	CHECK(plan.removeRevisions[0].msgId == 10);

	// Unselecting every record plans nothing.
	selected.assign(usage.items.size(), false);
	CHECK(SelectedCount(usage, selected) == 0);
	CHECK(SelectedBytes(usage, selected) == 0);
	plan = BuildDeletionPlan(usage, selected);
	CHECK(plan.removeDeleted.empty() && plan.removeRevisions.empty()
		&& plan.removeFiles.empty() && plan.estimatedBytes == 0);

	// Selecting everything plans removal of all records and all files.
	auto all = std::vector<bool>(usage.items.size(), true);
	plan = BuildDeletionPlan(usage, all);
	CHECK(plan.removeDeleted.size() == 2);
	CHECK(plan.removeRevisions.size() == 2);
	CHECK(plan.removeFiles.size() == 3);
	CHECK(plan.estimatedBytes == usage.totalBytes - usage.overheadBytes);

	if (Failures) {
		std::cerr << Failures << " failure(s)\n";
		return 1;
	}
	std::cout << "history cleanup logic tests passed\n";
	return 0;
}
