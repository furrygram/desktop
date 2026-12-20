// Adapted from AyuGram MessageHistory screen.
// Copyright @Radolyn, 2026; modified for VibeGram storage.
#include "mod/msghistory/history_item.h"

#include "mod/msghistory/mod_msg_history.h"
#include "mod/msghistory/history_inner.h"

#include "base/unixtime.h"
#include "data/data_channel.h"
#include "data/data_chat.h"
#include "data/data_session.h"
#include "data/data_user.h"
#include "history/view/history_view_element.h"
#include "history/history.h"
#include "history/history_item.h"
#include "ui/text/text_utilities.h"

namespace Mod::MessageHistory {
namespace {

[[nodiscard]] QString FromU16(const std::u16string &value) {
	return QString(
		reinterpret_cast<const QChar*>(value.data()),
		int(value.size()));
}

} // namespace

OwnedItem::OwnedItem(std::nullptr_t) {
}

OwnedItem::OwnedItem(
	not_null<HistoryView::ElementDelegate*> delegate,
	not_null<HistoryItem*> data)
: _data(data)
, _view(_data->createView(delegate)) {
}

OwnedItem::OwnedItem(OwnedItem &&other)
: _data(base::take(other._data))
, _view(base::take(other._view)) {
}

OwnedItem &OwnedItem::operator=(OwnedItem &&other) {
	if (this != &other) {
		const auto old = base::take(_data);
		_data = base::take(other._data);
		_view = base::take(other._view);
		if (old) {
			old->destroy();
		}
	}
	return *this;
}

OwnedItem::~OwnedItem() {
	clearView();
	if (_data) {
		_data->destroy();
	}
}

void OwnedItem::refreshView(
		not_null<HistoryView::ElementDelegate*> delegate) {
	_view = _data->createView(delegate);
}

void OwnedItem::clearView() {
	_view = nullptr;
}

void GenerateItems(
		not_null<HistoryView::ElementDelegate*> delegate,
		not_null<History*> history,
		const Logic::Record &record,
		Fn<void(OwnedItem item, TimeId sentDate, MsgId)> callback) {
	const auto owner = &history->owner();
	const auto fromRaw = PeerId(PeerIdHelper{ record.fromId });
	const auto from = record.fromId
		? owner->peerLoaded(fromRaw)
		: nullptr;
	const auto makeSimpleTextMessage = [&](TextWithEntities &&text) {
		auto flags = MessageFlags(MessageFlag::AdminLogEntry);
		if (from) {
			flags |= MessageFlag::HasFromId;
		} else {
			flags |= MessageFlag::HasPostAuthor;
		}
		const auto postAuthorText = FromU16(record.postAuthor);
		if (!postAuthorText.isEmpty()) {
			flags |= MessageFlag::HasPostAuthor;
		}
		const auto postAuthor = !postAuthorText.isEmpty()
			? postAuthorText
			: from
			? QString()
			: u"unknown user: %1"_q.arg(record.fromId);
		if (record.flags & Logic::Flag::Outgoing) {
			flags |= MessageFlag::Outgoing;
		}
		if (record.flags & Logic::Flag::Silent) {
			flags |= MessageFlag::Silent;
		}
		return history->makeMessage({
			.id = history->nextNonHistoryEntryId(),
			.flags = flags,
			.from = from ? from->id : PeerId(),
			.date = TimeId(record.date),
			.postAuthor = postAuthor,
		}, std::move(text), MTP_messageMediaEmpty());
	};

	auto text = TextWithEntities();
	if (record.text.empty()) {
		text = TextWithEntities::Simple(ReplyPreviewText(record));
	} else {
		text.text = FromU16(record.text);
		text.entities.reserve(int(record.entities.size()));
		for (const auto &entity : record.entities) {
			text.entities.push_back(EntityInText(
				static_cast<EntityType>(entity.type),
				entity.offset,
				entity.length,
				FromU16(entity.data)));
		}
	}
	const auto item = makeSimpleTextMessage(std::move(text));
	MarkDisplayItem(
		item,
		record.kind == Logic::Kind::Deleted,
		record.editDate != 0);
	callback(OwnedItem(delegate, item), TimeId(), MsgId(record.msgId));
}

} // namespace Mod::MessageHistory
