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

#include <QtCore/QCoreApplication>
#include <QtCore/QFileInfo>
#include <QtCore/QTimer>

#include <algorithm>
#include <memory>

#include "styles/style_settings.h"

namespace Mod::MessageHistoryCleanup {
namespace {

struct UsageState {
	rpl::variable<QString> label;
	rpl::variable<bool> has = false;
	rpl::variable<bool> clearing = false;
	std::shared_ptr<const ScanResult> latest;
};

[[nodiscard]] UsageState &State() {
	static auto result = new UsageState();
	return *result;
}

} // namespace

ScanResult ScanStorage(bool validateBlobs) {
	auto result = ScanResult();
	MessageHistory::Store::EnsureLoaded();
	const auto &database = MessageHistory::Store::GetDatabase(validateBlobs);

	const auto databaseInfo = QFileInfo(
		MessageHistory::Store::DatabasePath());
	result.databaseFileBytes = databaseInfo.exists()
		? std::uint64_t(std::max<qint64>(databaseInfo.size(), 0))
		: 0;
	// SQLite keeps freed pages for future writes. Count occupied storage,
	// not reusable pages; do not rewrite the whole shared DB with VACUUM.
	result.databaseFileBytes -= std::min(result.databaseFileBytes,
		MessageHistory::Store::ReusableDatabaseBytes());
	result.fileSizes = MessageHistory::Store::MediaFileSizes(false);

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

void PublishUsage(const ScanResult &scan) {
	auto &state = State();
	state.has = (scan.usage.totalBytes > 0);
	state.label = FormatUsageLabel(scan.usage);
}

void RefreshUsageState() {
	if (!IsClearing()) {
		PublishUsage(ScanStorage());
	}
}

std::shared_ptr<const ScanResult> LatestScan() {
	return State().latest;
}

bool IsClearing() {
	return State().clearing.current();
}

rpl::producer<bool> ClearingChanges() {
	return State().clearing.changes();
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
	builder.addSkip();
	builder.addDivider();
}

namespace {

constexpr auto kBatchSize = std::size_t(32);
namespace History = MessageHistory::Logic;

class CleanupTask final : public std::enable_shared_from_this<CleanupTask> {
public:
	CleanupTask(
		std::function<Main::Session*()> session,
		Logic::DeletionPlan plan,
		std::uint64_t beforeBytes,
		std::function<void(DeletionResult)> done)
	: _session(std::move(session))
	, _plan(std::move(plan))
	, _beforeBytes(beforeBytes)
	, _done(std::move(done)) {
	}

	void Schedule() {
		// Transactions and cache mutations never cross an event-loop yield.
		// The client stays responsive and incoming events can be processed.
		QTimer::singleShot(1, QCoreApplication::instance(),
			[self = shared_from_this()] { self->Step(); });
	}

private:
	void Step() {
		auto operations = std::vector<History::Operation>();
		operations.reserve(kBatchSize);
		while (operations.size() < kBatchSize
			&& _deleted < _plan.removeDeleted.size()) {
			operations.push_back(History::RemoveDeletedOp(
				std::move(_plan.removeDeleted[_deleted++])));
		}
		while (operations.size() < kBatchSize
			&& _revisions < _plan.removeRevisions.size()) {
			operations.push_back(History::RemoveRevisionOp(
				std::move(_plan.removeRevisions[_revisions++])));
		}
		if (!operations.empty()) {
			const auto removed = MessageHistory::Store::RemoveRecordsBatch(operations);
			if (!removed) {
				Finish(false);
				return;
			}
			// Retain only identifiers, never HistoryItem pointers across steps.
			// Check the deletion marker before updating the history cache.
			auto destroy = std::vector<History::Record>();
			const auto session = _session ? _session() : nullptr;
			if (session) {
				const auto account = MessageHistory::AccountId(session);
				for (const auto &operation : *removed) {
					const auto &record = operation.record;
					if (operation.type != History::OpType::RemoveDeleted
						|| record.accountId != account) {
						continue;
					}
					const auto item = Resolve(session, record);
					if (item && MessageHistory::IsDeleted(item)) {
						destroy.push_back(record);
					}
				}
			}
			MessageHistory::ForgetCleanupRecords(*removed);
			for (const auto &record : destroy) {
				if (const auto alive = _session ? _session() : nullptr) {
					if (MessageHistory::AccountId(alive) == record.accountId) {
						if (const auto item = Resolve(alive, record)) {
							item->destroy();
						}
					}
				}
			}
			_result.removedRecords += std::uint32_t(removed->size());
			Schedule();
			return;
		}
		if (_files < _plan.removeFiles.size()) {
			auto paths = std::vector<std::u16string>();
			paths.reserve(kBatchSize);
			while (paths.size() < kBatchSize && _files < _plan.removeFiles.size()) {
				paths.push_back(std::move(_plan.removeFiles[_files++]));
			}
			const auto removed = MessageHistory::Store::RemoveFilesBatch(paths);
			if (!removed) {
				Finish(false);
				return;
			}
			_result.removedFiles += *removed;
			Schedule();
			return;
		}
		Finish(true);
	}

	static HistoryItem *Resolve(
			Main::Session *session,
			const History::Record &record) {
		const auto peer = session->data().peerLoaded(
			PeerId(PeerIdHelper{ record.peerId }));
		return peer
			? session->data().message(peer->id, MsgId(record.msgId))
			: nullptr;
	}

	void Finish(bool success) {
		auto scan = ScanStorage(false);
		const auto after = scan.usage.totalBytes;
		_result.freedBytes = (_beforeBytes > after)
			? (_beforeBytes - after)
			: 0;
		_result.success = success;
		PublishUsage(scan);
		// Share the result only during the synchronous completion notification.
		// Do not retain a second full history database after the page is closed.
		State().latest = std::make_shared<const ScanResult>(std::move(scan));
		State().clearing = false;
		State().latest.reset();
		if (_done) {
			_done(_result);
		}
	}

	std::function<Main::Session*()> _session;
	Logic::DeletionPlan _plan;
	std::uint64_t _beforeBytes = 0;
	std::function<void(DeletionResult)> _done;
	std::size_t _deleted = 0;
	std::size_t _revisions = 0;
	std::size_t _files = 0;
	DeletionResult _result;
};

} // namespace

bool StartDeletion(
		std::function<Main::Session*()> session,
		Logic::DeletionPlan plan,
		std::uint64_t beforeBytes,
		std::function<void(DeletionResult)> done) {
	if (IsClearing()) {
		return false;
	}
	State().clearing = true;
	std::make_shared<CleanupTask>(
		std::move(session),
		std::move(plan),
		beforeBytes,
		std::move(done))->Schedule();
	return true;
}

} // namespace Mod::MessageHistoryCleanup
