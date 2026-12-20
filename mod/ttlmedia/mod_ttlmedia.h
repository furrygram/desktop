/*
This file is part of a custom tdesktop modification.
It is kept outside the official Telegram source tree.
*/
#pragma once

#include "base/basic_types.h"
#include "data/data_msg_id.h"
#include "rpl/rpl.h"
#include "ui/text/text_entity.h"

class DocumentData;
class HistoryItem;
class PhotoData;

namespace Ui {
class PopupMenu;
} // namespace Ui

namespace Mod::TtlMedia {

enum class StringId {
	Burn,
	OncePhotoNote,
	OnceVideoNote,
	ExpiringVideoNote,
	ExpiringVoiceNote,
};

[[nodiscard]] constexpr bool Enabled() {
	return true;
}

[[nodiscard]] bool SkipMarkContentsRead(
	not_null<HistoryItem*> item);

[[nodiscard]] QString Text(StringId id);
[[nodiscard]] rpl::producer<TextWithEntities> RichText(StringId id);

void ResolveContextMedia(
	HistoryItem *item,
	PhotoData *&photo,
	DocumentData *&document);
void SavePhotoWithDialog(
	not_null<PhotoData*> photo,
	FullMsgId origin);
void CopyPhotoToClipboard(
	not_null<PhotoData*> photo,
	FullMsgId origin);

void AddBurnAction(
	not_null<Ui::PopupMenu*> menu,
	HistoryItem *item);

} // namespace Mod::TtlMedia
