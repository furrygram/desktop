/*
This file is part of a custom tdesktop modification.
It is kept outside the official Telegram source tree.

Public adapter of the separate message-history cleanup module. Storage and
media-file ownership stay in Mod::MessageHistory; this module only scans the
storage, builds a deletion plan and asks the storage API to apply it.
*/
#include "mod/msghistorycleanup/mod_history_cleanup.h"

#include "mod/localization/mod_localization.h"
#include "mod/msghistory/mod_msg_history.h"
#include "mod/msghistory/mod_msg_history_store.h"

#include "base/basic_types.h"
#include "data/data_session.h"
#include "history/history.h"
#include "history/history_item.h"
#include "main/main_session.h"
#include "settings/settings_builder.h"
#include "ui/text/format_values.h"
#include "window/window_session_controller.h"

#include <QtCore/QDir>
#include <QtCore/QDirIterator>
#include <QtCore/QFileInfo>

#include "styles/style_settings.h"

namespace Mod::MessageHistoryCleanup {
namespace {

[[nodiscard]] std::u16string ToU16(const QString &value) {
	const auto data = reinterpret_cast<const char16_t*>(value.utf16());
	return std::u16string(data, std::size_t(value.size()));
}

[[nodiscard]] QString FromU16(const std::u16string &value) {
	return QString(
		reinterpret_cast<const QChar*>(value.data()),
		int(value.size()));
}

struct UsageState {
	rpl::variable<QString> label;
	rpl::variable<bool> has = false;
};

[[nodiscard]] UsageState &State() {
	static auto result = new UsageState();
	return *result;
}

} // namespace

ScanResult ScanStorage() {
	auto result = ScanResult();
	MessageHistory::Store::EnsureLoaded();
	const auto &database = MessageHistory::Store::GetDatabase();

	const auto databaseInfo = QFileInfo(
		MessageHistory::Store::DatabasePath());
	result.databaseFileBytes = databaseInfo.exists()
		? std::uint64_t(std::max<qint64>(databaseInfo.size(), 0))
		: 0;

	const auto root = QDir(
		MessageHistory::Store::MediaDirectory()).absolutePath();
	auto iterator = QDirIterator(
		root,
		QDir::Files | QDir::Hidden | QDir::NoSymLinks,
		QDirIterator::Subdirectories);
	const auto relativeRoot = QDir(root);
	while (iterator.hasNext()) {
		iterator.next();
		const auto info = iterator.fileInfo();
		const auto relative = u"vibedata_files/"_q
			+ relativeRoot.relativeFilePath(info.absoluteFilePath());
		result.fileSizes.emplace(
			ToU16(relative),
			std::uint64_t(std::max<qint64>(info.size(), 0)));
	}

	result.usage = Logic::BuildUsage(
		database.deleted(),
		database.revisions(),
		result.fileSizes,
		result.databaseFileBytes);
	return result;
}

QString FormatBytes(std::uint64_t bytes) {
	return Ui::FormatSizeText(qint64(bytes));
}

QString FormatUsageLabel(const Logic::Usage &usage) {
	return (usage.totalBytes > 0)
		? FormatBytes(usage.totalBytes)
		: Localization::Tr(Localization::String::CleanupEmptyLabel);
}

void RefreshUsageState() {
	const auto scan = ScanStorage();
	auto &state = State();
	state.has = (scan.usage.totalBytes > 0);
	state.label = FormatUsageLabel(scan.usage);
}

rpl::producer<QString> UsageLabelValue() {
	return State().label.value();
}

rpl::producer<bool> HasUsageValue() {
	return State().has.value();
}

void AddSettings(Settings::Builder::SectionBuilder &builder) {
	RefreshUsageState();
	const auto show = builder.showOther();
	builder.addSkip();
	builder.addSubsectionTitle(rpl::single(
		Localization::Tr(Localization::String::CleanupSectionTitle)));
	builder.addButton({
		.id = u"vibegram/msghistory_cleanup"_q,
		.title = rpl::single(Localization::Tr(
			Localization::String::CleanupStorageUsage)),
		.st = &st::settingsButtonNoIcon,
		.label = UsageLabelValue(),
		.onClick = [show] {
			if (show) {
				show(SettingsId());
			}
		},
		.keywords = {
			u"cleanup"_q,
			u"clear"_q,
			u"storage"_q,
			u"memory"_q,
			u"cache"_q,
			u"history"_q,
			u"deleted"_q,
			u"vibegram"_q,
		},
	});
}

DeletionResult ExecuteDeletion(
		Main::Session *session,
		const Logic::DeletionPlan &plan) {
	auto result = DeletionResult();
	const auto before = ScanStorage().usage.totalBytes;

	auto toDestroy = std::vector<not_null<HistoryItem*>>();
	if (session) {
		const auto accountId = MessageHistory::AccountId(session);
		for (const auto &record : plan.removeDeleted) {
			if (record.accountId != accountId) {
				continue;
			}
			const auto peer = session->data().peerLoaded(
				PeerId(PeerIdHelper{ record.peerId }));
			if (!peer) {
				continue;
			}
			const auto item = session->data().message(
				peer->id,
				MsgId(record.msgId));
			if (item && MessageHistory::IsDeleted(item)) {
				toDestroy.push_back(item);
			}
		}
	}

	for (const auto &record : plan.removeDeleted) {
		MessageHistory::Store::RemoveDeleted(record);
	}
	for (const auto &record : plan.removeRevisions) {
		MessageHistory::Store::RemoveRevision(record);
	}
	MessageHistory::Store::Compact();

	for (const auto &path : plan.removeFiles) {
		if (MessageHistory::Store::RemoveFile(FromU16(path))) {
			++result.removedFiles;
		}
	}

	MessageHistory::ReloadCaches();
	for (const auto &item : toDestroy) {
		item->destroy();
	}

	result.removedRecords = std::uint32_t(
		plan.removeDeleted.size() + plan.removeRevisions.size());
	const auto after = ScanStorage().usage.totalBytes;
	result.freedBytes = (before > after) ? (before - after) : 0;
	RefreshUsageState();
	return result;
}

} // namespace Mod::MessageHistoryCleanup
