/*
This file is part of a custom tdesktop modification.
It is kept outside the official Telegram source tree.
*/
#pragma once

#include "base/basic_types.h"
#include "rpl/rpl.h"
#include "ui/text/text_entity.h"

class HistoryItem;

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

[[nodiscard]] bool KeepUnreadOnMarkContentsRead(
	not_null<HistoryItem*> item);
[[nodiscard]] bool ShowBurntMediaNormally(
	not_null<const HistoryItem*> item);

[[nodiscard]] QString Text(StringId id);
[[nodiscard]] rpl::producer<TextWithEntities> RichText(StringId id);

void AddBurnAction(
	not_null<Ui::PopupMenu*> menu,
	HistoryItem *item);

} // namespace Mod::TtlMedia
