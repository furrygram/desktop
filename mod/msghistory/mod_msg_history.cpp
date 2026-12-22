/*
This file is part of a custom tdesktop modification.
It is kept outside the official Telegram source tree.
*/
#include "mod/msghistory/mod_msg_history.h"

#include "mod/deletedsaver/mod_deleted_saver.h"
#include "mod/localization/mod_localization.h"
#include "mod/msghistory/mod_msg_history_icons.h"
#include "mod/msghistory/history_section.h"
#include "mod/msghistory/mod_msg_history_store.h"
#include "mod/storage/mod_storage_qt.h"

#include "base/unixtime.h"
#include "data/data_changes.h"
#include "data/data_document.h"
#include "data/data_drafts.h"
#include "data/data_file_origin.h"
#include "data/data_media_types.h"
#include "data/data_photo.h"
#include "data/data_session.h"
#include "data/data_user.h"
#include "history/history.h"
#include "history/history_item.h"
#include "history/history_item_components.h"
#include "history/history_item_edition.h"
#include "lang/lang_keys.h"
#include "main/main_session.h"
#include "settings.h"
#include "ui/boxes/confirm_box.h"
#include "ui/painter.h"
#include "ui/text/custom_emoji_helper.h"
#include "ui/text/text_entity.h"
#include "ui/widgets/popup_menu.h"
#include "window/window_session_controller.h"

#include "styles/style_chat.h"
#include "styles/style_layers.h"
#include "styles/style_menu_icons.h"

#include <QtCore/QDir>
#include <QtCore/QFile>
#include <QtCore/QFileInfo>
#include <QtCore/QSettings>
#include <QtCore/QTimer>
#include <QtGui/QImage>
#include <QtGui/QPainter>
#include <QtGui/QPainterPath>

#include <algorithm>
#include <cmath>
#include <functional>
#include <memory>
#include <unordered_set>

namespace Mod::MessageHistory {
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

[[nodiscard]] PeerId PeerFromRaw(std::uint64_t raw) {
	return PeerId(PeerIdHelper{ raw });
}

[[nodiscard]] QString LegacySettingsPath() {
	return cWorkingDir() + u"tdata/vibegram_msghistory.ini"_q;
}

constexpr auto kSaveDeletedKey = "message_history.save_deleted";
constexpr auto kSaveEditsKey = "message_history.save_edits";
constexpr auto kSaveForBotsKey = "message_history.save_for_bots";
constexpr auto kReplaceMarksKey = "message_history.replace_marks_with_icons";
constexpr auto kTranslucentKey = "message_history.translucent_deleted";
constexpr auto kDeletedMarkKey = "message_history.deleted_mark";
constexpr auto kEditedMarkKey = "message_history.edited_mark";

void MigrateLegacySettings() {
	const auto path = LegacySettingsPath();
	if (!QFileInfo::exists(path)) {
		return;
	}
	auto settings = QSettings(path, QSettings::IniFormat);
	settings.beginGroup(u"MessageHistory"_q);
	auto ok = true;
	const auto migrateBool = [&](
			const char *key,
			const char *legacyKey,
			const QVariant &fallback) {
		if (!Mod::Storage::ConfigContains(QString::fromLatin1(key))) {
			ok = Mod::Storage::ConfigSet(
				QString::fromLatin1(key),
				settings.value(
					QString::fromLatin1(legacyKey),
					fallback).toBool()) && ok;
		}
	};
	const auto migrateString = [&](
			const char *key,
			const char *legacyKey,
			const QString &fallback) {
		if (!Mod::Storage::ConfigContains(QString::fromLatin1(key))) {
			ok = Mod::Storage::ConfigSet(
				QString::fromLatin1(key),
				settings.value(
					QString::fromLatin1(legacyKey),
					fallback).toString()) && ok;
		}
	};
	const auto defaults = Settings();
	migrateBool(
		"message_history.save_deleted",
		"saveDeleted",
		defaults.saveDeleted);
	migrateBool(
		"message_history.save_edits",
		"saveEdits",
		defaults.saveEdits);
	migrateBool(
		"message_history.save_for_bots",
		"saveForBots",
		defaults.saveForBots);
	migrateBool(
		"message_history.replace_marks_with_icons",
		"replaceMarksWithIcons",
		defaults.replaceMarksWithIcons);
	migrateBool(
		"message_history.translucent_deleted",
		"translucentDeleted",
		defaults.translucentDeleted);
	migrateString(
		"message_history.deleted_mark",
		"deletedMark",
		defaults.deletedMark);
	migrateString(
		"message_history.edited_mark",
		"editedMark",
		defaults.editedMark);
	settings.endGroup();
	if (ok) {
		QFile::remove(path);
	}
}

struct SettingsState {
	explicit SettingsState()
	: value(Load()) {
	}

	static Settings Load() {
		MigrateLegacySettings();
		auto result = Settings();
		result.saveDeleted = Mod::Storage::ConfigBool(
			kSaveDeletedKey,
			result.saveDeleted);
		result.saveEdits = Mod::Storage::ConfigBool(
			kSaveEditsKey,
			result.saveEdits);
		result.saveForBots = Mod::Storage::ConfigBool(
			kSaveForBotsKey,
			result.saveForBots);
		result.replaceMarksWithIcons = Mod::Storage::ConfigBool(
			kReplaceMarksKey,
			result.replaceMarksWithIcons);
		result.translucentDeleted = Mod::Storage::ConfigBool(
			kTranslucentKey,
			result.translucentDeleted);
		result.deletedMark = Mod::Storage::ConfigString(
			kDeletedMarkKey,
			result.deletedMark);
		result.editedMark = Mod::Storage::ConfigString(
			kEditedMarkKey,
			result.editedMark);
		return result;
	}

	static void Save(const Settings &settings) {
		Mod::Storage::ConfigSet(kSaveDeletedKey, settings.saveDeleted);
		Mod::Storage::ConfigSet(kSaveEditsKey, settings.saveEdits);
		Mod::Storage::ConfigSet(kSaveForBotsKey, settings.saveForBots);
		Mod::Storage::ConfigSet(
			kReplaceMarksKey,
			settings.replaceMarksWithIcons);
		Mod::Storage::ConfigSet(
			kTranslucentKey,
			settings.translucentDeleted);
		Mod::Storage::ConfigSet(kDeletedMarkKey, settings.deletedMark);
		Mod::Storage::ConfigSet(kEditedMarkKey, settings.editedMark);
	}

	void Update(Fn<void(Settings &)> change) {
		auto next = value.current();
		change(next);
		Save(next);
		value = next;
	}

	rpl::variable<Settings> value;
};

[[nodiscard]] SettingsState &State() {
	static auto result = new SettingsState();
	return *result;
}

struct Key {
	std::uint64_t account = 0;
	std::uint64_t peer = 0;
	std::uint32_t msg = 0;

	friend bool operator==(const Key &, const Key &) = default;
};

struct KeyHash {
	[[nodiscard]] std::size_t operator()(const Key &key) const {
		auto result = std::size_t(key.account);
		result ^= std::size_t(key.peer) * 0x9e3779b97f4a7c15ULL
			+ 0x9e3779b9 + (result << 6) + (result >> 2);
		result ^= std::size_t(key.msg) * 0xbf58476d1ce4e5b9ULL
			+ 0x9e3779b9 + (result << 6) + (result >> 2);
		return result;
	}
};

struct Caches {
	std::unordered_set<Key, KeyHash> deleted;
	std::unordered_set<Key, KeyHash> revisions;
	std::unordered_set<Key, KeyHash> forcedDeleted;
	std::unordered_set<Key, KeyHash> forcedEdited;
	std::unordered_set<Key, KeyHash> pendingLocalEdits;
	bool loaded = false;
};

[[nodiscard]] Caches &Cache() {
	static auto result = new Caches();
	return *result;
}

[[nodiscard]] Key KeyFor(const Logic::Record &record) {
	return { record.accountId, record.peerId, record.msgId };
}

[[nodiscard]] Key KeyFor(not_null<const HistoryItem*> item) {
	return {
		AccountId(&item->history()->session()),
		item->history()->peer->id.value,
		std::uint32_t(item->id.bare),
	};
}

void EnsureCaches() {
	auto &cache = Cache();
	if (cache.loaded) {
		return;
	}
	cache.loaded = true;
	const auto &database = Store::GetDatabase();
	for (const auto &record : database.deleted()) {
		cache.deleted.insert(KeyFor(record));
	}
	for (const auto &record : database.revisions()) {
		cache.revisions.insert(KeyFor(record));
	}
}

[[nodiscard]] bool IsUserBot(not_null<PeerData*> peer) {
	const auto user = peer->asUser();
	return user && user->isBot();
}

[[nodiscard]] bool SavablePeer(not_null<PeerData*> peer) {
	return !IsUserBot(peer) || GetSettings().saveForBots;
}

[[nodiscard]] QImage MarkerImage(bool trash) {
	static auto cache = QImage();
	static auto cacheSide = 0;
	static auto cacheTrash = false;
	const auto ratio = style::DevicePixelRatio();
	const auto side = std::max(
		12,
		int(std::round(st::msgDateFont->height * ratio)));
	if (!cache.isNull() && cacheSide == side && cacheTrash == trash) {
		return cache;
	}
	auto image = QImage(side, side, QImage::Format_ARGB32_Premultiplied);
	image.fill(Qt::transparent);
	auto p = QPainter(&image);
	p.setRenderHint(QPainter::Antialiasing);
	const auto s = float64(side) / 14.0;
	auto pen = QPen(Qt::white);
	pen.setCapStyle(Qt::RoundCap);
	pen.setJoinStyle(Qt::RoundJoin);
	pen.setWidthF(std::max(1.0, 1.45 * s));
	p.setPen(pen);
	p.setBrush(Qt::NoBrush);
	if (trash) {
		// Trash bin: lid, handle, body and vertical ribs.
		p.drawLine(QPointF(2.6 * s, 4.1 * s), QPointF(11.4 * s, 4.1 * s));
		p.drawLine(QPointF(5.3 * s, 2.4 * s), QPointF(8.7 * s, 2.4 * s));
		p.drawLine(QPointF(5.3 * s, 2.4 * s), QPointF(5.3 * s, 4.1 * s));
		p.drawLine(QPointF(8.7 * s, 2.4 * s), QPointF(8.7 * s, 4.1 * s));
		p.drawRoundedRect(
			QRectF(3.6 * s, 4.1 * s, 6.8 * s, 8.1 * s),
			0.8 * s,
			0.8 * s);
		p.drawLine(QPointF(5.6 * s, 6.0 * s), QPointF(5.6 * s, 10.2 * s));
		p.drawLine(QPointF(7.0 * s, 6.0 * s), QPointF(7.0 * s, 10.2 * s));
		p.drawLine(QPointF(8.4 * s, 6.0 * s), QPointF(8.4 * s, 10.2 * s));
	} else {
		// Pencil: barrel, ferrule and tip.
		p.drawLine(QPointF(10.8 * s, 3.2 * s), QPointF(11.2 * s, 3.7 * s));
		p.drawLine(QPointF(4.2 * s, 8.5 * s), QPointF(9.8 * s, 2.9 * s));
		p.drawLine(QPointF(8.3 * s, 4.4 * s), QPointF(10.5 * s, 6.6 * s));
		p.drawLine(QPointF(4.2 * s, 8.5 * s), QPointF(2.7 * s, 11.3 * s));
		p.drawLine(QPointF(2.7 * s, 11.3 * s), QPointF(5.5 * s, 9.8 * s));
	}
	p.end();
	cache = image;
	cacheSide = side;
	cacheTrash = trash;
	return cache;
}

[[nodiscard]] TextWithEntities MediaLabel(const Logic::MediaInfo &media) {
	switch (media.kind) {
	case Logic::MediaKind::Photo:
		return TextWithEntities::Simple(MediaKindLabel(media.kind));
	case Logic::MediaKind::Video:
	case Logic::MediaKind::VideoMessage:
	case Logic::MediaKind::Voice:
	case Logic::MediaKind::Gif:
	case Logic::MediaKind::Sticker:
	case Logic::MediaKind::Audio:
	case Logic::MediaKind::File:
	case Logic::MediaKind::Poll:
	case Logic::MediaKind::Location:
	case Logic::MediaKind::Contact:
	case Logic::MediaKind::WebPage:
	case Logic::MediaKind::Other:
		return TextWithEntities::Simple(MediaKindLabel(media.kind));
	case Logic::MediaKind::None:
		return {};
	}
	return {};
}

void FillMedia(not_null<const HistoryItem*> item, Logic::MediaInfo &info) {
	const auto media = item->media();
	if (!media) {
		return;
	}
	info.storage = Logic::MediaStorage::Pending;
	const auto document = media->document();
	const auto photo = media->photo();
	if (media->webpage() && !document) {
		info.kind = Logic::MediaKind::WebPage;
	} else if (document) {
		if (document->isVideoMessage()) {
			info.kind = Logic::MediaKind::VideoMessage;
		} else if (document->isVoiceMessage()) {
			info.kind = Logic::MediaKind::Voice;
		} else if (document->sticker()) {
			info.kind = Logic::MediaKind::Sticker;
		} else if (document->isAnimation()) {
			info.kind = Logic::MediaKind::Gif;
		} else if (document->isVideoFile()) {
			info.kind = Logic::MediaKind::Video;
		} else if (document->isSong() || document->isAudioFile()) {
			info.kind = Logic::MediaKind::Audio;
		} else {
			info.kind = Logic::MediaKind::File;
		}
		info.id = std::uint64_t(document->id);
		info.fileReference = ToU16(QString::fromLatin1(
			document->fileReference().toHex()));
		info.fileName = ToU16(document->filename());
		info.mimeType = ToU16(document->mimeString());
		info.size = std::uint64_t(std::max<int64>(document->size, 0));
		info.duration = std::uint32_t(
			std::max<int64>(document->duration(), 0) / 1000);
		info.width = std::uint32_t(std::max(document->dimensions.width(), 0));
		info.height = std::uint32_t(std::max(
			document->dimensions.height(),
			0));
		return;
	}
	if (photo) {
		info.kind = Logic::MediaKind::Photo;
		info.id = std::uint64_t(photo->id);
		info.fileReference = ToU16(QString::fromLatin1(
			photo->fileReference().toHex()));
		return;
	}
	if (media->poll()) {
		info.kind = Logic::MediaKind::Poll;
	} else if (media->location()) {
		info.kind = Logic::MediaKind::Location;
	} else if (media->sharedContact()) {
		info.kind = Logic::MediaKind::Contact;
	} else if (media->todolist()) {
		info.kind = Logic::MediaKind::Poll;
	} else {
		info.kind = Logic::MediaKind::Other;
	}
}

void WatchPendingMedia(const QString &relative, std::uint64_t expectedSize) {
	const auto pending = Store::PendingMediaDirectory() + u'/' + relative;
	auto lastSize = std::make_shared<qint64>(-1);
	auto attempts = std::make_shared<int>(0);
	auto tick = std::make_shared<std::function<void()>>();
	*tick = [=] {
		const auto info = QFileInfo(pending);
		if (info.exists() && info.isFile()) {
			const auto size = info.size();
			auto ready = false;
			if (expectedSize > 0) {
				ready = (std::uint64_t(std::max<qint64>(size, 0))
					== expectedSize);
			} else if (size > 0) {
				if (size == *lastSize) {
					ready = true;
				} else {
					*lastSize = size;
				}
			}
			if (ready && Store::ImportPendingMedia(relative, expectedSize)) {
				return;
			}
		}
		if (++(*attempts) < 240) {
			QTimer::singleShot(500, [tick] { (*tick)(); });
		}
	};
	QTimer::singleShot(500, [tick] { (*tick)(); });
}

void CaptureMediaFile(
		not_null<const HistoryItem*> item,
		Logic::Record &record) {
	if (record.media.kind == Logic::MediaKind::None) {
		return;
	}
	record.media.storage = Logic::MediaStorage::Pending;
	const auto media = item->media();
	if (!media) {
		return;
	}
	auto sourcePath = QString();
	auto extension = QString();
	DocumentData *downloadable = nullptr;
	if (const auto document = media->document()) {
		downloadable = document;
		sourcePath = document->filepath(true);
		const auto name = document->filename();
		if (!name.isEmpty()) {
			extension = QFileInfo(name).suffix();
		}
		if (extension.isEmpty()) {
			const auto mime = document->mimeString();
			if (mime == u"image/jpeg"_q) {
				extension = u"jpg"_q;
			} else if (mime == u"image/png"_q) {
				extension = u"png"_q;
			} else if (mime == u"video/mp4"_q) {
				extension = u"mp4"_q;
			} else if (mime == u"audio/ogg"_q) {
				extension = u"ogg"_q;
			} else if (mime == u"audio/mpeg"_q) {
				extension = u"mp3"_q;
			}
		}
	} else if (const auto photo = media->photo()) {
		sourcePath = photo->location(true).name();
	}
	if (!sourcePath.isEmpty() && QFileInfo::exists(sourcePath)
		&& extension.isEmpty()) {
		extension = QFileInfo(sourcePath).suffix();
	}
	if (extension.isEmpty()) {
		extension = u"bin"_q;
	}
	const auto directory = u"vibedata_files/%1/%2"_q
		.arg(record.accountId)
		.arg(record.peerId, 0, 16);
	const auto name = QString::number(record.msgId)
		+ u'_'
		+ QString::number(record.media.id)
		+ u'.'
		+ extension;
	const auto relative = directory + u'/' + name;
	if (!sourcePath.isEmpty() && QFileInfo::exists(sourcePath)) {
		auto source = QFile(sourcePath);
		if (source.open(QIODevice::ReadOnly)) {
			const auto bytes = source.readAll();
			source.close();
			if (!bytes.isEmpty() && Store::PutMedia(relative, bytes)) {
				record.media.storage = Logic::MediaStorage::Stored;
				record.media.relativePath = ToU16(relative);
				return;
			}
		}
	}
	if (downloadable) {
		const auto destination = Store::PendingMediaDirectory()
			+ u'/' + relative;
		QDir().mkpath(QFileInfo(destination).absolutePath());
		record.media.storage = Logic::MediaStorage::Pending;
		record.media.relativePath = ToU16(relative);
		const auto expectedSize = record.media.size;
		downloadable->save(
			item->fullId(),
			destination,
			LoadFromCloudOrLocal,
			true);
		WatchPendingMedia(relative, expectedSize);
	}
}

} // namespace

void ReloadCaches() {
	auto &cache = Cache();
	cache = Caches();
	EnsureCaches();
}

void ForgetCleanupRecords(const std::vector<Logic::Operation> &removed) {
	auto &cache = Cache();
	if (!cache.loaded) {
		return;
	}
	const auto &database = Store::GetDatabase(false);
	for (const auto &operation : removed) {
		const auto &record = operation.record;
		const auto key = KeyFor(record);
		if (operation.type == Logic::OpType::RemoveDeleted) {
			cache.deleted.erase(key);
			cache.forcedDeleted.erase(key);
		} else if (operation.type == Logic::OpType::RemoveRevision
			&& !database.hasRevisions(record.accountId, record.peerId, record.msgId)) {
			cache.revisions.erase(key);
		}
	}
}

Settings GetSettings() {
	return State().value.current();
}

rpl::producer<Settings> SettingsValue() {
	return State().value.value();
}

void SetSaveDeleted(bool value) {
	State().Update([=](Settings &settings) {
		settings.saveDeleted = value;
	});
}

void SetSaveEdits(bool value) {
	State().Update([=](Settings &settings) {
		settings.saveEdits = value;
	});
}

void SetSaveForBots(bool value) {
	State().Update([=](Settings &settings) {
		settings.saveForBots = value;
	});
}

void SetReplaceMarksWithIcons(bool value) {
	State().Update([=](Settings &settings) {
		settings.replaceMarksWithIcons = value;
	});
}

void SetTranslucentDeleted(bool value) {
	State().Update([=](Settings &settings) {
		settings.translucentDeleted = value;
	});
}

void SetDeletedMark(const QString &value) {
	State().Update([=](Settings &settings) {
		const auto trimmed = value.trimmed();
		settings.deletedMark = trimmed.isEmpty() ? u"??"_q : trimmed;
	});
}

void SetEditedMark(const QString &value) {
	State().Update([=](Settings &settings) {
		settings.editedMark = value.trimmed();
	});
}

void ResetDeletedMark() {
	SetDeletedMark(u"??"_q);
}

void ResetEditedMark() {
	SetEditedMark(QString());
}

QString DeletedMark() {
	const auto mark = GetSettings().deletedMark.trimmed();
	return mark.isEmpty() ? u"??"_q : mark;
}

QString EditedMark() {
	const auto mark = GetSettings().editedMark.trimmed();
	return mark.isEmpty()
		? Localization::Tr(Localization::String::DefaultEditedMark)
		: mark;
}

std::uint64_t AccountId(not_null<Main::Session*> session) {
	return session->userId().bare & PeerId::kChatTypeMask;
}

Logic::Record SnapshotItem(
		not_null<HistoryItem*> item,
		Logic::Kind kind) {
	auto result = Logic::Record();
	const auto history = item->history();
	const auto peer = history->peer;
	const auto session = &history->session();
	result.accountId = AccountId(session);
	result.peerId = peer->id.value;
	result.fromId = item->from()->id.value;
	result.msgId = item->id.bare;
	result.topicId = item->topicRootId().bare;
	result.date = item->date();
	result.kind = kind;
	if (const auto edited = item->Get<HistoryMessageEdited>()) {
		result.editDate = edited->date;
	} else {
		result.editDate = 0;
	}
	const auto reply = item->replyToFullId();
	if (item->replyToId()) {
		result.replyMsgId = item->replyToId().bare;
		result.replyPeerId = reply.peer.value;
		result.replyTopId = item->replyToTop().bare;
		result.flags |= Logic::Flag::HasReply;
	}
	if (item->out()) {
		result.flags |= Logic::Flag::Outgoing;
	}
	if (item->isService()) {
		result.flags |= Logic::Flag::Service;
	}
	if (item->isLocal()) {
		result.flags |= Logic::Flag::Local;
	}
	if (item->isRegular()) {
		result.flags |= Logic::Flag::Regular;
	}
	if (item->isSilent()) {
		result.flags |= Logic::Flag::Silent;
	}
	if (item->isPinned()) {
		result.flags |= Logic::Flag::Pinned;
	}
	if (item->isPost()) {
		result.flags |= Logic::Flag::Post;
	}
	if (item->hideEditedBadge()) {
		result.flags |= Logic::Flag::HideEdited;
	}
	if (item->Get<HistoryMessageForwarded>()) {
		result.flags |= Logic::Flag::Forwarded;
	}
	result.postAuthor = ToU16(item->originalPostAuthor());
	const auto text = item->originalText();
	result.text = ToU16(text.text);
	result.entities.reserve(std::size_t(text.entities.size()));
	for (const auto &entity : text.entities) {
		result.entities.push_back(Logic::Entity{
			.type = std::uint8_t(entity.type()),
			.offset = entity.offset(),
			.length = entity.length(),
			.data = ToU16(entity.data()),
		});
	}
	FillMedia(item, result.media);
	const auto fileType = DeletedSaver::Logic::FileTypeFor(
		result.media.kind);
	const auto skipFile = (kind == Logic::Kind::Deleted)
		&& fileType
		&& !DeletedSaver::ShouldCaptureFile(
			result.accountId,
			peer,
			result.media.kind);
	if (skipFile) {
		result.media.storage = Logic::MediaStorage::None;
		result.media.relativePath.clear();
	} else {
		CaptureMediaFile(item, result);
	}
	return result;
}

void BeforeEdit(not_null<HistoryItem*> item, const MTPDmessage &data) {
	if (!GetSettings().saveEdits) {
		return;
	}
	if (item->isLocal() || item->isService()) {
		return;
	}
	if (!SavablePeer(item->history()->peer)) {
		return;
	}
	EnsureCaches();
	auto &cache = Cache();
	const auto key = KeyFor(item);
	if (cache.pendingLocalEdits.erase(key) > 0) {
		return;
	}
	const auto edition = HistoryMessageEdition(
		&item->history()->session(),
		data);
	const auto textChanged = (edition.textWithEntities.text
			!= item->originalText().text)
		|| (edition.textWithEntities.entities
			!= item->originalText().entities);
	const auto currentEdited = item->Get<HistoryMessageEdited>();
	const auto currentEditDate = currentEdited ? currentEdited->date : TimeId(0);
	const auto editDateChanged = (edition.editDate > 0)
		&& (edition.editDate != currentEditDate);
	const auto unknownEditDate = (edition.editDate <= 0);
	if (!textChanged
		&& !editDateChanged
		&& (!unknownEditDate || (!edition.mtpMedia && !edition.richPage))) {
		return;
	}
	auto record = SnapshotItem(item, Logic::Kind::Revision);
	Store::Append(Logic::AddRevisionOp(record));
	cache.revisions.insert(KeyFor(record));
}

void BeforeLocalEdit(not_null<HistoryItem*> item) {
	if (!GetSettings().saveEdits) {
		return;
	}
	if (item->isLocal() || item->isService()) {
		return;
	}
	if (!SavablePeer(item->history()->peer)) {
		return;
	}
	EnsureCaches();
	auto &cache = Cache();
	auto record = SnapshotItem(item, Logic::Kind::Revision);
	const auto key = KeyFor(record);
	Store::Append(Logic::AddRevisionOp(record));
	cache.revisions.insert(key);
	cache.pendingLocalEdits.insert(key);
}

bool KeepDeletedMessage(not_null<HistoryItem*> item) {
	if (!GetSettings().saveDeleted) {
		return false;
	}
	if (item->isLocal() || item->isScheduled()) {
		return false;
	}
	const auto peer = item->history()->peer;
	if (!SavablePeer(peer)) {
		return false;
	}
	EnsureCaches();
	auto record = SnapshotItem(item, Logic::Kind::Deleted);
	Store::Append(Logic::UpsertDeletedOp(record));
	Cache().deleted.insert(KeyFor(record));
	item->history()->owner().requestItemViewRefresh(item);
	return true;
}

bool IsDeleted(not_null<const HistoryItem*> item) {
	EnsureCaches();
	const auto key = KeyFor(item);
	return Cache().deleted.contains(key)
		|| Cache().forcedDeleted.contains(key);
}

bool HasRevisions(not_null<const HistoryItem*> item) {
	EnsureCaches();
	return Cache().revisions.contains(KeyFor(item));
}

float DeletedOpacity(not_null<const HistoryItem*> item) {
	return (GetSettings().translucentDeleted
			&& GetSettings().saveDeleted
			&& IsDeleted(item))
		? 0.7f
		: 1.f;
}

bool HiddenInline(not_null<const HistoryItem*> item) {
	EnsureCaches();
	const auto key = KeyFor(item);
	if (Cache().forcedDeleted.contains(key)) {
		return false;
	}
	return Cache().deleted.contains(key)
		&& !GetSettings().saveDeleted;
}

bool ShouldShowDeletedMarker(not_null<const HistoryItem*> item) {
	return GetSettings().saveDeleted && IsDeleted(item);
}

bool ShouldShowEditedMarker(not_null<const HistoryItem*> item) {
	if (!GetSettings().saveEdits) {
		return false;
	}
	EnsureCaches();
	return item->Get<HistoryMessageEdited>() != nullptr
		|| Cache().forcedEdited.contains(KeyFor(item));
}

void MarkDisplayItem(
		not_null<HistoryItem*> item,
		bool deleted,
		bool edited) {
	EnsureCaches();
	auto &cache = Cache();
	const auto key = KeyFor(item);
	if (deleted) {
		cache.forcedDeleted.insert(key);
	} else {
		cache.forcedDeleted.erase(key);
	}
	if (edited) {
		cache.forcedEdited.insert(key);
	} else {
		cache.forcedEdited.erase(key);
	}
}

TextWithEntities DeletedMarkText(
		not_null<Ui::Text::CustomEmojiHelper*>) {
	const auto settings = GetSettings();
	if (!settings.replaceMarksWithIcons) {
		return TextWithEntities::Simple(DeletedMark() + u' ');
	}
	auto result = Ui::Text::IconEmoji(&DeletedMarkIcon());
	result.append(' ');
	return result;
}

TextWithEntities EditedMarkText(
		not_null<Ui::Text::CustomEmojiHelper*>) {
	const auto settings = GetSettings();
	if (!settings.replaceMarksWithIcons) {
		return TextWithEntities::Simple(EditedMark() + u' ');
	}
	auto result = Ui::Text::IconEmoji(&EditedMarkIcon());
	result.append(' ');
	return result;
}

bool HasContextAction(not_null<const HistoryItem*> item) {
	return GetSettings().saveEdits
		&& !item->hideEditedBadge()
		&& HasRevisions(item);
}

bool AddContextActions(
		not_null<Ui::PopupMenu*> menu,
		not_null<HistoryItem*> item,
		not_null<Window::SessionController*> controller) {
	if (!HasContextAction(item)) {
		return false;
	}
	const auto weak = base::make_weak(controller.get());
	menu->addAction(
		Localization::Tr(Localization::String::HistoryMenu),
		[=] {
			if (const auto strong = weak.get()) {
				ShowHistorySection(strong, item);
			}
		},
		&EditsHistoryMenuIcon());
	return true;
}

void AddPeerMenuActions(
		not_null<Window::SessionController*> controller,
		not_null<PeerData*> peer,
		MsgId topicId,
		const Ui::Menu::MenuCallback &addAction) {
	if (!GetSettings().saveDeleted || !SavablePeer(peer)) {
		return;
	}
	const auto weak = base::make_weak(controller.get());
	addAction(
		Localization::Tr(Localization::String::ViewDeleted),
		[=] {
			if (const auto strong = weak.get()) {
				ShowDeletedSection(strong, peer, topicId);
			}
		},
		&st::menuIconArchive);
	addAction(
		Localization::Tr(Localization::String::ClearDeleted),
		[=] {
			const auto strong = weak.get();
			if (!strong) {
				return;
			}
			strong->show(Ui::MakeConfirmBox({
				.text = Localization::Tr(
					Localization::String::ClearDeletedConfirm),
				.confirmed = [=](Fn<void()> &&close) {
					ClearDeletedForPeer(peer, topicId);
					if (const auto alive = weak.get()) {
						alive->showToast(Localization::Tr(
							Localization::String::ClearDeletedDone));
					}
					close();
				},
				.confirmText = Localization::Tr(
					Localization::String::ClearDeletedAction),
				.cancelText = tr::lng_cancel(tr::now),
				.confirmStyle = &st::attentionBoxButton,
			}));
		},
		&st::menuIconClear);
}

void ShowDeletedSection(
		not_null<Window::SessionController*> controller,
		not_null<PeerData*> peer,
		MsgId topicId) {
	controller->showSection(MakeDeletedMemento(peer, topicId));
}

void ShowHistorySection(
		not_null<Window::SessionController*> controller,
		not_null<HistoryItem*> item) {
	controller->showSection(MakeRevisionsMemento(item->history()->peer, item->fullId()));
}

void ClearDeletedForPeer(not_null<PeerData*> peer, MsgId topicId) {
	const auto session = &peer->session();
	const auto accountId = AccountId(session);
	const auto records = Store::Deleted(
		accountId,
		peer->id.value,
		topicId.bare);
	auto toDestroy = std::vector<not_null<HistoryItem*>>();
	for (const auto &record : records) {
		if (const auto item = session->data().message(
				peer->id,
				MsgId(record.msgId))) {
			if (IsDeleted(item)) {
				toDestroy.push_back(item);
			}
		}
	}
	Store::ClearDeleted(accountId, peer->id.value, topicId.bare);
	ReloadCaches();
	for (const auto &item : toDestroy) {
		item->destroy();
	}
}

void ClearDeletedForAll(not_null<Main::Session*> session) {
	const auto accountId = AccountId(session);
	Store::Append(Logic::ClearDeletedOp(accountId, 0, 0));
	ReloadCaches();
}

const std::vector<Logic::Record> &EmptyRecords() {
	static const auto result = std::vector<Logic::Record>();
	return result;
}

QString MediaKindLabel(Logic::MediaKind kind) {
	using Localization::String;
	switch (kind) {
	case Logic::MediaKind::Photo:
		return Localization::Tr(String::ReplyPhoto);
	case Logic::MediaKind::Video:
		return Localization::Tr(String::ReplyVideo);
	case Logic::MediaKind::VideoMessage:
		return Localization::Tr(String::ReplyVideoMessage);
	case Logic::MediaKind::Voice:
		return Localization::Tr(String::ReplyVoice);
	case Logic::MediaKind::Gif:
		return Localization::Tr(String::ReplyGif);
	case Logic::MediaKind::Sticker:
		return Localization::Tr(String::ReplySticker);
	case Logic::MediaKind::Audio:
		return Localization::Tr(String::ReplyAudio);
	case Logic::MediaKind::File:
		return Localization::Tr(String::ReplyFile);
	case Logic::MediaKind::Poll:
		return Localization::Tr(String::ReplyPoll);
	case Logic::MediaKind::Location:
		return Localization::Tr(String::ReplyLocation);
	case Logic::MediaKind::Contact:
		return Localization::Tr(String::ReplyContact);
	case Logic::MediaKind::WebPage:
		return Localization::Tr(String::ReplyWebPage);
	case Logic::MediaKind::Other:
		return Localization::Tr(String::ReplyOtherMedia);
	case Logic::MediaKind::None:
		return {};
	}
	return Localization::Tr(String::ReplyOtherMedia);
}

QString ReplyPreviewText(const Logic::Record &record) {
	const auto text = FromU16(record.text);
	if (!text.isEmpty()) {
		return text;
	}
	if (record.media.kind != Logic::MediaKind::None) {
		return MediaKindLabel(record.media.kind);
	}
	if (record.flags & Logic::Flag::Service) {
		return Localization::Tr(Localization::String::ServiceMessage);
	}
	return {};
}

std::vector<Logic::Record> StoredDeleted(
		not_null<Main::Session*> session,
		PeerId peerId,
		MsgId topicId) {
	return Store::Deleted(AccountId(session), peerId.value, topicId.bare);
}

std::vector<Logic::Record> StoredRevisions(
		not_null<Main::Session*> session,
		PeerId peerId,
		MsgId msgId) {
	return Store::Revisions(AccountId(session), peerId.value, msgId.bare);
}

std::optional<Logic::Record> StoredDeletedById(
		not_null<Main::Session*> session,
		FullMsgId fullId) {
	const auto records = Store::Deleted(
		AccountId(session),
		fullId.peer.value,
		0);
	const auto i = std::find_if(
		records.begin(),
		records.end(),
		[&](const Logic::Record &record) {
			return record.msgId == fullId.msg.bare;
		});
	return (i != records.end()) ? std::make_optional(*i) : std::nullopt;
}

bool HasStoredDeleted(
		not_null<Main::Session*> session,
		PeerId peerId,
		MsgId topicId) {
	return Store::HasDeleted(
		AccountId(session),
		peerId.value,
		topicId.bare);
}

void ReplyToRecord(
		not_null<Window::SessionController*> controller,
		not_null<PeerData*> peer,
		const Logic::Record &record,
		MsgId topicId) {
	const auto session = &peer->session();
	const auto history = peer->owner().history(peer);
	const auto msgId = MsgId(record.msgId);
	auto target = session->data().message(peer->id, msgId);
	if (!target) {
		auto flags = MessageFlags();
		if (record.fromId && record.fromId != peer->id.value) {
			flags |= MessageFlag::HasFromId;
		}
		if (!record.postAuthor.empty()) {
			flags |= MessageFlag::HasPostAuthor;
		}
		if (record.flags & Logic::Flag::Outgoing) {
			flags |= MessageFlag::Outgoing;
		}
		auto fields = HistoryItemCommonFields{
			.id = msgId,
			.flags = flags,
			.from = record.fromId
				? PeerFromRaw(record.fromId)
				: peer->id,
			.date = TimeId(record.date),
			.postAuthor = FromU16(record.postAuthor),
		};
		auto text = TextWithEntities();
		const auto plain = FromU16(record.text);
		if (!plain.isEmpty()) {
			text.text = plain;
			text.entities.reserve(int(record.entities.size()));
			for (const auto &entity : record.entities) {
				text.entities.push_back(EntityInText(
					static_cast<EntityType>(entity.type),
					entity.offset,
					entity.length,
					FromU16(entity.data)));
			}
		} else {
			text = MediaLabel(record.media);
			if (text.empty() && (record.flags & Logic::Flag::Service)) {
				text = TextWithEntities::Simple(
					Localization::Tr(
						Localization::String::ServiceMessage));
			}
		}
		target = history->makeMessage(
			std::move(fields),
			text,
			MTP_messageMediaEmpty());
	}
	const auto rootId = MsgId(topicId.bare
		? topicId.bare
		: record.topicId);
	const auto monoforumPeerId = PeerId();
	const auto draft = history->localDraft(rootId, monoforumPeerId);
	auto text = draft ? draft->textWithTags : TextWithTags();
	auto reply = FullReplyTo{
		.messageId = target->fullId(),
		.topicRootId = rootId,
		.monoforumPeerId = monoforumPeerId,
	};
	history->setLocalDraft(std::make_unique<Data::Draft>(
		text,
		reply,
		draft ? draft->suggest : SuggestOptions(),
		draft ? draft->cursor : MessageCursor(),
		Data::WebPageDraft()));
	history->clearLocalEditDraft(rootId, monoforumPeerId);
	session->changes().entryUpdated(
		history,
		Data::EntryUpdate::Flag::LocalDraftSet);
	controller->showBackFromStack();
}

} // namespace Mod::MessageHistory
