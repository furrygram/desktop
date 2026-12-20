/*
This file is part of a custom tdesktop modification.
It is kept outside the official Telegram source tree.
*/
#include "mod/messagedetails/mod_message_details.h"

#include "mod/messagedetails/mod_message_details_logic.h"
#include "mod/localization/mod_localization.h"

#include "apiwrap.h"
#include "base/basic_types.h"
#include "base/weak_ptr.h"
#include "data/data_channel.h"
#include "data/data_document.h"
#include "data/data_media_types.h"
#include "data/data_peer.h"
#include "data/data_peer_id.h"
#include "data/data_photo.h"
#include "data/data_session.h"
#include "data/data_user.h"
#include "data/data_web_page.h"
#include "history/history.h"
#include "history/history_item.h"
#include "history/history_item_components.h"
#include "lang/lang_instance.h"
#include "lang/lang_keys.h"
#include "main/main_session.h"
#include "ui/layers/generic_box.h"
#include "ui/text/text_utilities.h"
#include "ui/vertical_list.h"
#include "ui/widgets/labels.h"
#include "ui/widgets/popup_menu.h"
#include "ui/wrap/vertical_layout.h"
#include "window/window_session_controller.h"

#include "styles/style_boxes.h"
#include "styles/style_layers.h"
#include "styles/style_menu_icons.h"
#include "styles/style_settings.h"
#include "styles/style_widgets.h"

#include <QtCore/QDateTime>
#include <QtCore/QStringList>

#include <vector>

namespace Mod::MessageDetails {
namespace {

using namespace Logic;
using Localization::String;

struct Field {
	QString label;
	QString value;
};

struct Section {
	QString title;
	std::vector<Field> fields;
};

[[nodiscard]] QString Loc(String id) {
	return Localization::Tr(id);
}

[[nodiscard]] QString FormatDate(TimeId date) {
	if (!date) {
		return {};
	}
	const auto dt = QDateTime::fromSecsSinceEpoch(date);
	return dt.toString(u"yyyy-MM-dd HH:mm:ss"_q)
		+ u" (unix: "_q
		+ QString::number(date)
		+ u')';
}

[[nodiscard]] QString PeerKind(not_null<PeerData*> peer) {
	if (const auto user = peer->asUser()) {
		if (user->isSelf()) {
			return Loc(String::PeerSavedMessages);
		}
		return user->isBot()
			? Loc(String::PeerBot)
			: Loc(String::PeerUser);
	} else if (const auto channel = peer->asChannel()) {
		return channel->isMegagroup()
			? Loc(String::PeerSupergroup)
			: Loc(String::PeerChannel);
	}
	return Loc(String::PeerGroup);
}

[[nodiscard]] QString BotPeerId(not_null<PeerData*> peer) {
	const auto bare = peer->id.value & PeerId::kChatTypeMask;
	if (peer->isChannel()) {
		return u"-"_q + QString::number(
			std::uint64_t(1000000000000ULL) + bare);
	} else if (peer->isChat()) {
		return u"-"_q + QString::number(bare);
	}
	return QString::number(bare);
}

[[nodiscard]] QString DocumentKind(not_null<DocumentData*> document) {
	if (document->sticker()) {
		return Loc(String::DocSticker);
	} else if (document->isVideoMessage()) {
		return Loc(String::DocVideoMessage);
	} else if (document->isVoiceMessage()) {
		return Loc(String::DocVoiceMessage);
	} else if (document->isAnimation() || document->isGifv()) {
		return Localization::Tr(Localization::String::DocGif);
	} else if (document->isVideoFile()) {
		return Loc(String::DocVideo);
	} else if (document->isSong()) {
		return Loc(String::DocAudio);
	} else if (document->isAudioFile()) {
		return Loc(String::DocAudioFile);
	} else if (document->isImage()) {
		return Loc(String::DocImage);
	}
	return Loc(String::DocDocument);
}

[[nodiscard]] QString MediaKind(not_null<Data::Media*> media) {
	if (media->photo()) {
		return Loc(String::MediaPhoto);
	} else if (const auto document = media->document()) {
		return DocumentKind(document);
	} else if (media->poll()) {
		return Loc(String::MediaPoll);
	} else if (media->todolist()) {
		return Loc(String::MediaTodoList);
	} else if (media->webpage()) {
		return Loc(String::MediaWebPage);
	} else if (media->location()) {
		return Loc(String::MediaLocation);
	} else if (media->sharedContact()) {
		return Loc(String::MediaContact);
	} else if (media->call()) {
		return Loc(String::MediaCall);
	} else if (media->game()) {
		return Loc(String::MediaGame);
	} else if (media->invoice()) {
		return Loc(String::MediaInvoice);
	} else if (media->gift()) {
		return Loc(String::MediaGift);
	} else if (media->giveawayStart() || media->giveawayResults()) {
		return Loc(String::MediaGiveaway);
	} else if (media->storyId()) {
		return Loc(String::MediaStory);
	} else if (media->paper()) {
		return Loc(String::MediaWallpaper);
	}
	return Loc(String::MediaGeneric);
}

void AddField(
		std::vector<Field> &fields,
		const QString &label,
		const QString &value) {
	if (!value.isEmpty()) {
		fields.push_back({ label, value });
	}
}

[[nodiscard]] std::vector<Section> BuildSections(not_null<HistoryItem*> item) {
	auto sections = std::vector<Section>();
	const auto peer = item->history()->peer.get();
	const auto peerBare = peer->id.value & PeerId::kChatTypeMask;
	const auto text = item->originalText();

	{
		auto fields = std::vector<Field>();
		AddField(fields, Loc(String::FieldMessageId),
			QString::number(item->id.bare));
		AddField(fields, Loc(String::FieldFullId),
			QString::number(item->fullId().peer.value)
				+ u':'
				+ QString::number(item->id.bare));
		AddField(fields, Loc(String::FieldChat), peer->name());
		AddField(fields, Loc(String::FieldChatType), PeerKind(peer));
		AddField(fields,
			Loc(String::FieldChatIdTelegram),
			QString::number(peerBare));
		AddField(fields,
			Loc(String::FieldChatIdBot),
			BotPeerId(peer));
		AddField(fields, Loc(String::FieldPeerIdRaw),
			QString::number(peer->id.value));
		AddField(fields, Loc(String::FieldSender),
			item->from()->name());
		AddField(fields, Loc(String::FieldSenderId),
			QString::number(item->from()->id.value & PeerId::kChatTypeMask));
		if (const auto author = item->author(); author.get() != item->from().get()) {
			AddField(fields, Loc(String::FieldAuthor), author->name());
		}
		if (const auto bot = item->viaBot()) {
			const auto name = bot->username().isEmpty()
				? bot->name()
				: (u'@' + bot->username());
			AddField(fields, Loc(String::FieldViaBot), name);
		}
		AddField(fields, Loc(String::FieldDate),
			FormatDate(item->date()));
		if (const auto edited = item->Get<HistoryMessageEdited>();
			edited && edited->date) {
			AddField(fields, Loc(String::FieldEdited),
				FormatDate(edited->date));
		}
		if (const auto forwarded = item->Get<HistoryMessageForwarded>()) {
			auto from = forwarded->originalSender
				? forwarded->originalSender->name()
				: forwarded->originalPostAuthor;
			if (from.isEmpty() && forwarded->originalHiddenSenderInfo) {
				from = forwarded->originalHiddenSenderInfo->name;
			}
			if (from.isEmpty()) {
				from = Loc(String::HiddenSender);
			}
			AddField(fields, Loc(String::FieldForwardedFrom), from);
			if (forwarded->originalDate) {
				AddField(fields, Loc(String::FieldOriginalDate),
					FormatDate(forwarded->originalDate));
			}
			if (forwarded->originalId) {
				AddField(fields, Loc(String::FieldOriginalId),
					QString::number(forwarded->originalId.bare));
			}
		}
		if (const auto replyId = item->replyToId()) {
			AddField(fields, Loc(String::FieldReplyTo),
				u'#' + QString::number(replyId.bare));
		}
		if (const auto topicId = item->topicRootId()) {
			AddField(fields, Loc(String::FieldTopic),
				u'#' + QString::number(topicId.bare));
		}
		AddField(fields, Loc(String::FieldDirection),
			item->out()
				? Loc(String::ValueOutgoing)
				: Loc(String::ValueIncoming));
		auto kind = item->isService()
			? Loc(String::ValueService)
			: item->isEphemeral()
			? Loc(String::ValueEphemeral)
			: item->isRegular()
			? Loc(String::ValueRegular)
			: Loc(String::ValueLocal);
		AddField(fields, Loc(String::FieldMessageKind), kind);

		auto flags = QStringList();
		if (item->isPinned()) {
			flags.push_back(Loc(String::FlagPinned));
		}
		if (item->isSilent()) {
			flags.push_back(Loc(String::FlagSilent));
		}
		if (item->isScheduled()) {
			flags.push_back(Loc(String::FlagScheduled));
		}
		if (item->isPost()) {
			flags.push_back(Loc(String::FlagPost));
		}
		if (item->isEphemeral()) {
			flags.push_back(Loc(String::FlagEphemeral));
		}
		if (const auto media = item->media(); media && media->hasSpoiler()) {
			flags.push_back(Loc(String::FlagSpoiler));
		}
		if (!flags.isEmpty()) {
			AddField(fields, Loc(String::FieldFlags),
				flags.join(u", "_q));
		}
		if (item->viewsCount() >= 0) {
			AddField(fields, Loc(String::FieldViews),
				QString::number(item->viewsCount()));
		}
		if (item->repliesCount() >= 0) {
			AddField(fields, Loc(String::FieldReplies),
				QString::number(item->repliesCount()));
		}
		if (item->hasDirectLink()) {
			const auto link = item->history()->session().api()
				.exportDirectMessageLink(item, false);
			AddField(fields, Loc(String::FieldLink), link);
		}
		if (item->ttlDestroyAt() > 0) {
			AddField(fields, Loc(String::FieldExpires),
				FormatDate(item->ttlDestroyAt()));
		}
		if (const auto media = item->media()) {
			if (media->ttlSeconds() > 0) {
				AddField(fields, Loc(String::FieldMediaTtl),
					QString::fromStdString(FormatDuration(
						std::int64_t(media->ttlSeconds()))));
			}
		}
		if (const auto markup = item->Get<HistoryMessageReplyMarkup>();
			markup && !markup->data.rows.empty()) {
			auto count = 0;
			for (const auto &row : markup->data.rows) {
				count += int(row.size());
			}
			AddField(fields, Loc(String::FieldInlineButtons),
				QString::number(count));
		}
		if (!fields.empty()) {
			sections.push_back({ Loc(String::SectionGeneral),
				std::move(fields) });
		}
	}
	if (const auto media = item->media()) {
		auto fields = std::vector<Field>();
		AddField(fields, Loc(String::FieldMediaKind),
			MediaKind(media));
		if (const auto photo = media->photo()) {
			AddField(fields, Loc(String::FieldPhotoId),
				QString::number(photo->id));
			const auto width = photo->width();
			const auto height = photo->height();
			if (width > 0 && height > 0) {
				AddField(fields, Loc(String::FieldDimensions),
					QString("%1 × %2").arg(width).arg(height));
			}
			if (const auto bytes = photo->imageByteSize(Data::PhotoSize::Large);
				bytes > 0) {
				AddField(fields, Loc(String::FieldFileSize),
					QString::fromStdString(FormatBytes(
						std::uint64_t(bytes)))
						+ u" ("_q
						+ QString::number(bytes)
						+ u" B)"_q);
			}
		}
		if (const auto document = media->document()) {
			AddField(fields, Loc(String::FieldDocumentId),
				QString::number(document->id));
			if (!document->filename().isEmpty()) {
				AddField(fields, Loc(String::FieldFileName),
					document->filename());
			}
			if (!document->mimeString().isEmpty()) {
				AddField(fields, Localization::Tr(Localization::String::FieldMime), document->mimeString());
			}
			if (document->size > 0) {
				const auto size = std::uint64_t(document->size);
				AddField(fields, Loc(String::FieldFileSize),
					QString::fromStdString(FormatBytes(size))
						+ u" ("_q
						+ QString::number(document->size)
						+ u" B)"_q);
			}
			if (document->dimensions.width() > 0
				&& document->dimensions.height() > 0) {
				AddField(fields, Loc(String::FieldResolution),
					QString("%1 × %2")
						.arg(document->dimensions.width())
						.arg(document->dimensions.height()));
			}
			if (document->duration() > 0) {
				AddField(fields, Loc(String::FieldDuration),
					QString::fromStdString(FormatDuration(
						document->duration() / 1000)));
			}
		}
		if (const auto page = media->webpage()) {
			if (!page->title.isEmpty()) {
				AddField(fields, Loc(String::FieldTitle), page->title);
			}
			if (!page->url.isEmpty()) {
				AddField(fields, Localization::Tr(Localization::String::FieldUrl), page->url);
			}
		}
		if (const auto contact = media->sharedContact()) {
			const auto name = (contact->firstName + u' ' + contact->lastName).trimmed();
			if (!name.isEmpty()) {
				AddField(fields, Loc(String::FieldName), name);
			}
			if (!contact->phoneNumber.isEmpty()) {
				AddField(fields, Loc(String::FieldPhone),
					contact->phoneNumber);
			}
		}
		if (!fields.empty()) {
			sections.push_back({ Loc(String::MediaGeneric),
				std::move(fields) });
		}
	}
	if (!text.text.isEmpty()) {
		auto fields = std::vector<Field>();
		AddField(fields, Loc(String::FieldLength),
			QString::number(text.text.size())
				+ Loc(String::CharsSuffix));
		AddField(fields, Loc(String::FieldEntities),
			QString::number(int(text.entities.size())));
		const auto truncated = QString::fromStdString(TruncateText(
		text.text.toStdString(),
			1500));
		AddField(fields, Loc(String::FieldText), truncated);
		sections.push_back({ Loc(String::SectionContent),
			std::move(fields) });
	}
	return sections;
}

[[nodiscard]] QString BuildPlainText(const std::vector<Section> &sections) {
	auto result = QString();
	const auto newline = QChar(u'\n');
	for (const auto &section : sections) {
		result += u"=== "_q + section.title + u" ==="_q + newline;
		for (const auto &field : section.fields) {
			result += field.label + u": "_q + field.value + newline;
		}
		if (&section != &sections.back()) {
			result += newline;
		}
	}
	return result;
}

void ShowDetails(
		not_null<Window::SessionController*> controller,
		not_null<HistoryItem*> item) {
	auto sections = BuildSections(item);
	const auto plain = BuildPlainText(sections);
	const auto title = Loc(String::MessageInfoTitle);
	const auto copyAll = Loc(String::CopyAll);
	const auto copied = Loc(String::CopiedToast);
	const auto weak = base::make_weak(controller);
	controller->show(Box([=, sections = std::move(sections)](
			not_null<Ui::GenericBox*> box) {
		box->setTitle(title);
		box->setWidth(st::boxWideWidth);
		const auto layout = box->verticalLayout();
		for (const auto &section : sections) {
			Ui::AddSubsectionTitle(layout, rpl::single(section.title));
			for (const auto &field : section.fields) {
				auto row = layout->add(
					object_ptr<Ui::VerticalLayout>(layout.get()),
					st::defaultBoxDividerLabelPadding);
				row->add(object_ptr<Ui::FlatLabel>(
					row,
					field.label,
					st::settingsExperimentalAbout));
				const auto value = row->add(object_ptr<Ui::FlatLabel>(
					row,
					rpl::single(TextWithEntities{ field.value }),
					st::settingsExperimentalTitle));
				value->setSelectable(true);
				value->setBreakEverywhere(true);
				value->setTryMakeSimilarLines(true);
				value->setContextCopyText(field.value);
			}
		}
		Ui::AddSkip(layout, st::boxTopMargin);
		box->addButton(rpl::single(copyAll), [=] {
			TextUtilities::SetClipboardText({ plain });
			if (const auto strong = weak.get()) {
				strong->showToast(copied);
			}
		});
		box->addButton(tr::lng_close(), [=] {
			box->closeBox();
		});
	}));
}

} // namespace

void AddAction(
		Ui::PopupMenu *menu,
		HistoryItem *item,
		Window::SessionController *controller) {
	if (!menu || !item || !controller) {
		return;
	}
	const auto weak = base::make_weak(controller);
	const auto itemId = item->fullId();
	menu->addAction(
		Loc(String::MessageInfoTitle),
		[weak, itemId] {
			const auto strong = weak.get();
			if (!strong) {
				return;
			}
			const auto item = strong->session().data().message(itemId);
			if (!item) {
				return;
			}
			ShowDetails(strong, item);
		},
		&st::menuIconInfo);
}

} // namespace Mod::MessageDetails
