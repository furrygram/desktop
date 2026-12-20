/*
This file is part of a custom tdesktop modification.
It is kept outside the official Telegram source tree.
*/
#include "mod/ttlmedia/mod_ttlmedia.h"

#include "mod/ttlmedia/mod_ttlmedia_logic.h"

#include "apiwrap.h"
#include "base/weak_ptr.h"
#include "core/application.h"
#include "core/file_utilities.h"
#include "data/data_document.h"
#include "data/data_file_origin.h"
#include "data/data_media_types.h"
#include "data/data_photo.h"
#include "data/data_photo_media.h"
#include "data/data_session.h"
#include "history/history.h"
#include "history/history_item.h"
#include "lang/lang_instance.h"
#include "lang/lang_keys.h"
#include "main/main_session.h"
#include "ui/widgets/popup_menu.h"

#include "styles/style_menu_icons.h"

#include <memory>

namespace Mod::TtlMedia {

bool SkipMarkContentsRead(not_null<HistoryItem*> item) {
	const auto media = item->media();
	return Enabled() && Logic::SkipMarkRead(
		item->isIncomingUnreadMedia(),
		media && media->ttlSeconds() > 0);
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

void ResolveContextMedia(
		HistoryItem *item,
		PhotoData *&photo,
		DocumentData *&document) {
	if (!Enabled() || !item || photo || document) {
		return;
	}
	const auto media = item->media();
	if (!media || media->ttlSeconds() <= 0) {
		return;
	}
	photo = media->photo();
	if (!photo) {
		document = media->document();
	}
}

namespace {

void WithLoadedPhoto(
		not_null<PhotoData*> photo,
		FullMsgId origin,
		Fn<void(not_null<Data::PhotoMedia*>)> done) {
	auto media = photo->activeMediaView();
	if (!media) {
		media = photo->createMediaView();
	}
	if (!media) {
		return;
	}
	if (media->loaded()) {
		done(media.get());
		return;
	}
	auto lifetime = std::make_shared<rpl::lifetime>();
	photo->session().data().photoLoadProgress(
	) | rpl::on_next([=](not_null<PhotoData*> loadedPhoto) {
		if (loadedPhoto.get() != photo.get()) {
			return;
		}
		if (photo->failed(Data::PhotoSize::Large)) {
			lifetime->destroy();
			return;
		}
		if (!media->loaded()) {
			return;
		}
		const auto rawMedia = media.get();
		lifetime->destroy();
		done(rawMedia);
	}, *lifetime);
	photo->load(Data::PhotoSize::Large, origin);
}

} // namespace

void SavePhotoWithDialog(
		not_null<PhotoData*> photo,
		FullMsgId origin) {
	WithLoadedPhoto(photo, origin, [=](not_null<Data::PhotoMedia*> media) {
		const auto filter = u"JPEG Image (*.jpg);;"_q
			+ FileDialog::AllFilesFilter();
		const auto session = &media->owner()->session();
		FileDialog::GetWritePath(
			Core::App().getFileDialogParent(),
			tr::lng_save_photo(tr::now),
			filter,
			filedialogDefaultName(u"photo"_q, u".jpg"_q),
			crl::guard(session, [=](const QString &result) {
				if (!result.isEmpty()) {
					media->saveToFile(result);
				}
			}));
	});
}

void CopyPhotoToClipboard(
		not_null<PhotoData*> photo,
		FullMsgId origin) {
	WithLoadedPhoto(photo, origin, [](not_null<Data::PhotoMedia*> media) {
		media->setToClipboard();
	});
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
				item->clearMediaAsExpired();
			}
		}).send();
	}, &st::menuIconTTL);
}

} // namespace Mod::TtlMedia
