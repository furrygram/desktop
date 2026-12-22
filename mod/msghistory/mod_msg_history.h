/*
This file is part of a custom tdesktop modification.
It is kept outside the official Telegram source tree.
*/
#pragma once

#include "base/basic_types.h"
#include "mod/msghistory/mod_msg_history_logic.h"
#include "rpl/rpl.h"
#include "ui/text/text_entity.h"
#include "ui/widgets/menu/menu_add_action_callback.h"

#include <QtCore/QString>

#include <optional>
#include <vector>

class HistoryItem;
class MTPDmessage;
class PeerData;

namespace Main {
class Session;
}

namespace Ui {
class PopupMenu;
namespace Text {
class CustomEmojiHelper;
} // namespace Text
} // namespace Ui

namespace Window {
class SessionController;
} // namespace Window

namespace Settings::Builder {
class SectionBuilder;
} // namespace Settings::Builder

namespace Mod::MessageHistory {

struct Settings {
	bool saveDeleted = true;
	bool saveEdits = true;
	bool saveForBots = false;
	bool replaceMarksWithIcons = true;
	bool translucentDeleted = false;
	QString deletedMark = u"??"_q;
	QString editedMark;
};

[[nodiscard]] Settings GetSettings();
[[nodiscard]] rpl::producer<Settings> SettingsValue();
void SetSaveDeleted(bool value);
void SetSaveEdits(bool value);
void SetSaveForBots(bool value);
void SetReplaceMarksWithIcons(bool value);
void SetTranslucentDeleted(bool value);
void SetDeletedMark(const QString &value);
void SetEditedMark(const QString &value);
void ResetDeletedMark();
void ResetEditedMark();
[[nodiscard]] QString DeletedMark();
[[nodiscard]] QString EditedMark();

void AddSettings(::Settings::Builder::SectionBuilder &builder);

[[nodiscard]] std::uint64_t AccountId(not_null<Main::Session*> session);
[[nodiscard]] Logic::Record SnapshotItem(
	not_null<HistoryItem*> item,
	Logic::Kind kind);

// Official-file hooks.
void BeforeEdit(not_null<HistoryItem*> item, const MTPDmessage &data);
void BeforeLocalEdit(not_null<HistoryItem*> item);
bool KeepDeletedMessage(not_null<HistoryItem*> item);
void ReloadCaches();
void ForgetCleanupRecords(const std::vector<Logic::Operation> &removed);
bool IsDeleted(not_null<const HistoryItem*> item);
[[nodiscard]] bool HasRevisions(not_null<const HistoryItem*> item);
[[nodiscard]] float DeletedOpacity(not_null<const HistoryItem*> item);
[[nodiscard]] bool HiddenInline(not_null<const HistoryItem*> item);
[[nodiscard]] bool ShouldShowDeletedMarker(not_null<const HistoryItem*> item);
[[nodiscard]] bool ShouldShowEditedMarker(not_null<const HistoryItem*> item);
void MarkDisplayItem(
	not_null<HistoryItem*> item,
	bool deleted,
	bool edited);

[[nodiscard]] TextWithEntities DeletedMarkText(
	not_null<Ui::Text::CustomEmojiHelper*> helper);
[[nodiscard]] TextWithEntities EditedMarkText(
	not_null<Ui::Text::CustomEmojiHelper*> helper);

// Context menu and chat menu actions.
[[nodiscard]] bool HasContextAction(not_null<const HistoryItem*> item);
bool AddContextActions(
	not_null<Ui::PopupMenu*> menu,
	not_null<HistoryItem*> item,
	not_null<Window::SessionController*> controller);
void AddPeerMenuActions(
	not_null<Window::SessionController*> controller,
	not_null<PeerData*> peer,
	MsgId topicId,
	const Ui::Menu::MenuCallback &addAction);

// Reference point for dialogs/actions.
void ShowDeletedSection(
	not_null<Window::SessionController*> controller,
	not_null<PeerData*> peer,
	MsgId topicId);
void ShowHistorySection(
	not_null<Window::SessionController*> controller,
	not_null<HistoryItem*> item);
void ClearDeletedForPeer(not_null<PeerData*> peer, MsgId topicId);
void ClearDeletedForAll(not_null<Main::Session*> session);

[[nodiscard]] const std::vector<Logic::Record> &EmptyRecords();
[[nodiscard]] QString MediaKindLabel(Logic::MediaKind kind);
[[nodiscard]] QString ReplyPreviewText(const Logic::Record &record);

// Used by the custom message history section.
[[nodiscard]] std::vector<Logic::Record> StoredDeleted(
	not_null<Main::Session*> session,
	PeerId peerId,
	MsgId topicId);
[[nodiscard]] std::vector<Logic::Record> StoredRevisions(
	not_null<Main::Session*> session,
	PeerId peerId,
	MsgId msgId);
[[nodiscard]] std::optional<Logic::Record> StoredDeletedById(
	not_null<Main::Session*> session,
	FullMsgId fullId);
[[nodiscard]] bool HasStoredDeleted(
	not_null<Main::Session*> session,
	PeerId peerId,
	MsgId topicId);
void ReplyToRecord(
	not_null<Window::SessionController*> controller,
	not_null<PeerData*> peer,
	const Logic::Record &record,
	MsgId topicId);

} // namespace Mod::MessageHistory
