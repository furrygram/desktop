/*
This file is part of a custom tdesktop modification.
It is kept outside the official Telegram source tree.

Pure model for the separate message-history cleanup module. The module only
reads and plans changes against the history storage; it does not own the
database or media files.
*/
#pragma once

#include "mod/msghistory/mod_msg_history_logic.h"

#include <array>
#include <cstddef>
#include <cstdint>
#include <map>
#include <string>
#include <vector>

namespace Mod::MessageHistoryCleanup::Logic {

namespace History = Mod::MessageHistory::Logic;

enum class Category : std::uint8_t {
	Photos = 0,
	Videos,
	VideoMessages,
	Voice,
	Files,
	Gif,
	Stickers,
	Audio,
	Other,
	Count,
};

constexpr auto kCategoryCount = static_cast<std::size_t>(Category::Count);

[[nodiscard]] Category CategoryFor(const History::Record &record);

struct Item {
	History::Record record;
	Category category = Category::Other;
	std::uint64_t databaseBytes = 0;
	std::uint64_t fileBytes = 0;
	bool hasFile = false;
};

struct CategorySummary {
	std::uint64_t totalBytes = 0;
	std::uint64_t databaseBytes = 0;
	std::uint64_t fileBytes = 0;
	std::uint32_t records = 0;
	std::uint32_t files = 0;
};

struct OrphanFile {
	std::u16string path;
	std::uint64_t size = 0;
};

struct Usage {
	std::vector<Item> items;
	std::array<CategorySummary, kCategoryCount> categories{};
	std::vector<OrphanFile> orphanFiles;
	std::uint64_t totalBytes = 0;
	std::uint64_t databaseBytes = 0;
	std::uint64_t fileBytes = 0;
	std::uint64_t overheadBytes = 0;
};

[[nodiscard]] Usage BuildUsage(
	const std::vector<History::Record> &deleted,
	const std::vector<History::Record> &revisions,
	const std::map<std::u16string, std::uint64_t> &fileSizes,
	std::uint64_t databaseFileBytes);

struct DeletionPlan {
	std::vector<History::Record> removeDeleted;
	std::vector<History::Record> removeRevisions;
	std::vector<std::u16string> removeFiles;
	std::uint64_t estimatedBytes = 0;
};

[[nodiscard]] std::uint64_t SelectedBytes(
	const Usage &usage,
	const std::vector<bool> &selected);

[[nodiscard]] std::uint32_t SelectedCount(
	const Usage &usage,
	const std::vector<bool> &selected);

[[nodiscard]] DeletionPlan BuildDeletionPlan(
	const Usage &usage,
	const std::vector<bool> &selected);

} // namespace Mod::MessageHistoryCleanup::Logic
