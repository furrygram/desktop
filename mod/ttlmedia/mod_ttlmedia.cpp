/*
This file is part of a custom tdesktop modification.
It is kept outside the official Telegram source tree.
*/
#include "mod/ttlmedia/mod_ttlmedia.h"

#include "mod/ttlmedia/mod_ttlmedia_logic.h"

#include "apiwrap.h"
#include "base/weak_ptr.h"
#include "data/data_media_types.h"
#include "data/data_session.h"
#include "history/history.h"
#include "history/history_item.h"
#include "history/history_item_components.h"
#include "lang/lang_instance.h"
#include "main/main_session.h"
#include "ui/widgets/popup_menu.h"

#include "styles/style_menu_icons.h"

namespace Mod::TtlMedia {

bool KeepUnreadOnMarkContentsRead(not_null<HistoryItem*> item) {
	const auto media = item->media();
	return Logic::KeepUnreadOnMarkRead(
		item->isIncomingUnreadMedia(),
		media && media->ttlSeconds() > 0);
}

bool ShowBurntMediaNormally(not_null<const HistoryItem*> item) {
	const auto media = item->media();
	return Enabled()
		&& media
		&& media->ttlSeconds() > 0
		&& !item->hasUnreadMediaFlag()
		&& !item->Get<HistoryServiceSelfDestruct>();
}

QString Text(StringId id) {
	const auto language = Logic::ResolveLanguage(
		Lang::GetInstance().id().toStdString());
	const auto russian = (language == Logic::Language::Russian);
	switch (id) {
	case StringId::Burn:
		return russian ? u"Сжечь"_q : u"Burn"_q;
	case StringId::OncePhotoNote:
		return russian
			? u"Это фото можно смотреть бесконечно."_q
			: u"This photo can be viewed indefinitely."_q;
	case StringId::OnceVideoNote:
		return russian
			? u"Это видео можно смотреть бесконечно."_q
			: u"This video can be viewed indefinitely."_q;
	case StringId::ExpiringVideoNote:
		return russian
			? u"Это видеосообщение можно смотреть сколько угодно раз."_q
			: u"This video message can be played as many times as you want."_q;
	case StringId::ExpiringVoiceNote:
		return russian
			? u"Это голосовое сообщение можно слушать сколько угодно раз."_q
			: u"This voice message can be played as many times as you want."_q;
	}
	return {};
}

rpl::producer<TextWithEntities> RichText(StringId id) {
	return rpl::single(TextWithEntities{ Text(id) });
}

void AddBurnAction(
		not_null<Ui::PopupMenu*> menu,
		HistoryItem *item) {
	if (!item) {
		return;
	}
	const auto media = item->media();
	if (!Logic::CanBurn(
			media != nullptr,
			media && media->ttlSeconds() > 0,
			item->out(),
			item->hasUnreadMediaFlag())) {
		return;
	}
	const auto weak = base::make_weak(&item->history()->session());
	const auto itemId = item->fullId();
	menu->addAction(Text(StringId::Burn), [weak, itemId] {
		const auto session = weak.get();
		if (!session) {
			return;
		}
		const auto ids = MTP_vector<MTPint>(1, MTP_int(itemId.msg));
		session->api().request(MTPmessages_ReadMessageContents(
			ids
		)).done([weak, itemId](const MTPmessages_AffectedMessages &result) {
			const auto session = weak.get();
			if (!session) {
				return;
			}
			if (const auto peer = session->data().peer(itemId.peer)) {
				session->api().applyAffectedMessages(peer, result);
			}
			if (const auto item = session->data().message(itemId)) {
				item->markContentsRead();
			}
		}).send();
	}, &st::menuIconTTL);
}

} // namespace Mod::TtlMedia
