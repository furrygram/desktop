// Adapted from AyuGram MessageHistory screen.
// Copyright @Radolyn, 2026; modified for VibeGram storage.
#pragma once

#include "mod/msghistory/mod_msg_history_logic.h"

class History;

namespace HistoryView {
class ElementDelegate;
class Element;
} // namespace HistoryView

namespace Mod::MessageHistory {

class OwnedItem;

void GenerateItems(
	not_null<HistoryView::ElementDelegate*> delegate,
	not_null<History*> history,
	const Logic::Record &record,
	Fn<void(OwnedItem item, TimeId sentDate, MsgId)> callback);

class OwnedItem {
public:
	OwnedItem(std::nullptr_t = nullptr);
	OwnedItem(
		not_null<HistoryView::ElementDelegate*> delegate,
		not_null<HistoryItem*> data);
	OwnedItem(const OwnedItem &other) = delete;
	OwnedItem &operator=(const OwnedItem &other) = delete;
	OwnedItem(OwnedItem &&other);
	OwnedItem &operator=(OwnedItem &&other);
	~OwnedItem();

	[[nodiscard]] HistoryView::Element *get() const {
		return _view.get();
	}

	[[nodiscard]] HistoryView::Element *operator->() const {
		return get();
	}

	[[nodiscard]] operator HistoryView::Element*() const {
		return get();
	}

	void refreshView(not_null<HistoryView::ElementDelegate*> delegate);
	void clearView();

private:
	HistoryItem *_data = nullptr;
	std::unique_ptr<HistoryView::Element> _view;

};

} // namespace Mod::MessageHistory
