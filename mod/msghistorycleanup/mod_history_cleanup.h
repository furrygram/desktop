/*
This file is part of a custom tdesktop modification.
It is kept outside the official Telegram source tree.

Public adapter of the separate message-history cleanup module. Storage and
media-file ownership stay in Mod::MessageHistory; this module only scans the
storage, builds a deletion plan and asks the storage API to apply it.
*/
#pragma once

#include "mod/msghistorycleanup/mod_history_cleanup_logic.h"

#include "rpl/rpl.h"
#include "settings/settings_type.h"

#include <QtCore/QString>

#include <cstdint>
#include <functional>
#include <map>
#include <memory>
#include <string>
#include <vector>

namespace Main {
class Session;
} // namespace Main

namespace Settings::Builder {
class SectionBuilder;
} // namespace Settings::Builder

namespace Mod::MessageHistoryCleanup {

struct ScanResult {
	Logic::Usage usage;
	std::map<std::u16string, std::uint64_t> fileSizes;
	std::uint64_t databaseFileBytes = 0;
};

struct DeletionResult {
	std::uint64_t freedBytes = 0;
	std::uint32_t removedRecords = 0;
	std::uint32_t removedFiles = 0;
	bool success = true;
};

[[nodiscard]] ScanResult ScanStorage(bool validateBlobs = true);
[[nodiscard]] std::shared_ptr<const ScanResult> LatestScan();
[[nodiscard]] bool IsClearing();
[[nodiscard]] rpl::producer<bool> ClearingChanges();
[[nodiscard]] QString FormatBytes(std::uint64_t bytes);
[[nodiscard]] QString FormatUsageLabel(const Logic::Usage &usage);
[[nodiscard]] rpl::producer<QString> UsageLabelValue();
[[nodiscard]] rpl::producer<bool> HasUsageValue();
void RefreshUsageState();
void PublishUsage(const ScanResult &scan);

void AddSettings(Settings::Builder::SectionBuilder &builder);
[[nodiscard]] Settings::Type SettingsId();

// Starts a queued, bounded cleanup on the GUI thread. The session resolver
// must remain safe after a controller has been destroyed.
[[nodiscard]] bool StartDeletion(
	std::function<Main::Session*()> session,
	Logic::DeletionPlan plan,
	std::uint64_t beforeBytes,
	std::function<void(DeletionResult)> done);

} // namespace Mod::MessageHistoryCleanup
