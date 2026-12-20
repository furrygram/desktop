/*
This file is part of a custom tdesktop modification.
It is kept outside the official Telegram source tree.
*/
#include "mod/msghistorycleanup/mod_history_cleanup_logic.h"

#include <algorithm>
#include <set>

namespace Mod::MessageHistoryCleanup::Logic {
namespace {

[[nodiscard]] std::uint32_t Timestamp(const History::Record &record) {
	return record.editDate ? record.editDate : record.date;
}

[[nodiscard]] bool SelectedAt(
		const std::vector<bool> &selected,
		std::size_t index) {
	return index < selected.size() && selected[index];
}

} // namespace

Category CategoryFor(const History::Record &record) {
	switch (record.media.kind) {
	case History::MediaKind::Photo:
		return Category::Photos;
	case History::MediaKind::Video:
		return Category::Videos;
	case History::MediaKind::VideoMessage:
		return Category::VideoMessages;
	case History::MediaKind::Voice:
		return Category::Voice;
	case History::MediaKind::File:
		return Category::Files;
	case History::MediaKind::Gif:
		return Category::Gif;
	case History::MediaKind::Sticker:
		return Category::Stickers;
	case History::MediaKind::Audio:
		return Category::Audio;
	case History::MediaKind::None:
	case History::MediaKind::Poll:
	case History::MediaKind::Location:
	case History::MediaKind::Contact:
	case History::MediaKind::WebPage:
	case History::MediaKind::Other:
		return Category::Other;
	}
	return Category::Other;
}

Usage BuildUsage(
		const std::vector<History::Record> &deleted,
		const std::vector<History::Record> &revisions,
		const std::map<std::u16string, std::uint64_t> &fileSizes,
		std::uint64_t databaseFileBytes) {
	auto result = Usage();
	result.items.reserve(deleted.size() + revisions.size());

	const auto add = [&](const History::Record &record, bool isDeleted) {
		auto item = Item();
		item.record = record;
		item.record.kind = isDeleted
			? History::Kind::Deleted
			: History::Kind::Revision;
		item.category = CategoryFor(record);
		const auto operation = isDeleted
			? History::UpsertDeletedOp(item.record)
			: History::AddRevisionOp(item.record);
		item.databaseBytes = History::EncodeOperation(operation).size();
		result.items.push_back(std::move(item));
	};
	for (const auto &record : deleted) {
		add(record, true);
	}
	for (const auto &record : revisions) {
		add(record, false);
	}

	std::stable_sort(
		result.items.begin(),
		result.items.end(),
		[](const Item &a, const Item &b) {
			const auto left = Timestamp(a.record);
			const auto right = Timestamp(b.record);
			if (left != right) {
				return left > right;
			}
			if (a.record.date != b.record.date) {
				return a.record.date > b.record.date;
			}
			return a.record.msgId > b.record.msgId;
		});

	auto usedFiles = std::set<std::u16string>();
	auto liveDatabaseBytes = std::uint64_t();
	for (auto &item : result.items) {
		const auto index = static_cast<std::size_t>(item.category);
		auto &category = result.categories[index];
		const auto path = item.record.media.relativePath;
		if (!path.empty() && fileSizes.contains(path)) {
			const auto size = fileSizes.find(path)->second;
			if (usedFiles.insert(path).second) {
				item.fileBytes = size;
				item.hasFile = true;
				category.fileBytes += size;
				++category.files;
				result.fileBytes += size;
			} else {
				item.hasFile = true;
			}
		}
		liveDatabaseBytes += item.databaseBytes;
		category.databaseBytes += item.databaseBytes;
		category.totalBytes += item.databaseBytes + item.fileBytes;
		++category.records;
	}

	const auto otherIndex = static_cast<std::size_t>(Category::Other);
	auto &other = result.categories[otherIndex];
	for (const auto &[path, size] : fileSizes) {
		if (usedFiles.contains(path)) {
			continue;
		}
		result.orphanFiles.push_back(OrphanFile{
			.path = path,
			.size = size,
		});
		other.fileBytes += size;
		other.totalBytes += size;
		++other.files;
		result.fileBytes += size;
	}

	result.databaseBytes = std::max(databaseFileBytes, liveDatabaseBytes);
	result.overheadBytes = result.databaseBytes - liveDatabaseBytes;
	other.databaseBytes += result.overheadBytes;
	other.totalBytes += result.overheadBytes;

	result.totalBytes = result.databaseBytes + result.fileBytes;
	return result;
}

std::uint64_t SelectedBytes(
		const Usage &usage,
		const std::vector<bool> &selected) {
	auto result = std::uint64_t();
	for (auto i = std::size_t(); i != usage.items.size(); ++i) {
		if (SelectedAt(selected, i)) {
			result += usage.items[i].databaseBytes + usage.items[i].fileBytes;
		}
	}
	return result;
}

std::uint32_t SelectedCount(
		const Usage &usage,
		const std::vector<bool> &selected) {
	auto result = std::uint32_t();
	for (auto i = std::size_t(); i != usage.items.size(); ++i) {
		if (SelectedAt(selected, i)) {
			++result;
		}
	}
	return result;
}

DeletionPlan BuildDeletionPlan(
		const Usage &usage,
		const std::vector<bool> &selected) {
	auto result = DeletionPlan();
	if (SelectedCount(usage, selected) == 0) {
		return result;
	}

	auto remainingFiles = std::set<std::u16string>();
	for (auto i = std::size_t(); i != usage.items.size(); ++i) {
		const auto &item = usage.items[i];
		if (!SelectedAt(selected, i) && item.hasFile) {
			remainingFiles.insert(item.record.media.relativePath);
		}
	}

	auto removeFiles = std::set<std::u16string>();
	auto databaseBytes = std::uint64_t();
	for (auto i = std::size_t(); i != usage.items.size(); ++i) {
		const auto &item = usage.items[i];
		if (!SelectedAt(selected, i)) {
			continue;
		}
		databaseBytes += item.databaseBytes;
		if (item.record.kind == History::Kind::Deleted) {
			result.removeDeleted.push_back(item.record);
		} else {
			result.removeRevisions.push_back(item.record);
		}
		if (item.hasFile
			&& !remainingFiles.contains(item.record.media.relativePath)) {
			removeFiles.insert(item.record.media.relativePath);
		}
	}

	auto fileBytes = std::uint64_t();
	for (const auto &item : usage.items) {
		if (item.hasFile
			&& item.fileBytes > 0
			&& removeFiles.contains(item.record.media.relativePath)) {
			fileBytes += item.fileBytes;
		}
	}

	for (const auto &orphan : usage.orphanFiles) {
		removeFiles.insert(orphan.path);
		fileBytes += orphan.size;
	}

	result.removeFiles.assign(removeFiles.begin(), removeFiles.end());
	result.estimatedBytes = databaseBytes + fileBytes;
	return result;
}

} // namespace Mod::MessageHistoryCleanup::Logic
