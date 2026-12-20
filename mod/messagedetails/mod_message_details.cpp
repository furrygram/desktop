/*
This file is part of a custom tdesktop modification.
It is kept outside the official Telegram source tree.
*/
#include "mod/messagedetails/mod_message_details.h"

#include "mod/messagedetails/mod_message_details_logic.h"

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

struct Field {
	QString label;
	QString value;
};

struct Section {
	QString title;
	std::vector<Field> fields;
};

[[nodiscard]] bool Russian() {
	return ResolveLanguage(Lang::GetInstance().id().toStdString())
		== Language::Russian;
}

[[nodiscard]] QString Loc(const QString &russian, const QString &english) {
	return Russian() ? russian : english;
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
			return Loc(u"Сохранённые сообщения"_q, u"Saved messages"_q);
		}
		return user->isBot()
			? Loc(u"Бот"_q, u"Bot"_q)
			: Loc(u"Пользователь"_q, u"User"_q);
	} else if (const auto channel = peer->asChannel()) {
		return channel->isMegagroup()
			? Loc(u"Супергруппа"_q, u"Supergroup"_q)
			: Loc(u"Канал"_q, u"Channel"_q);
	}
	return Loc(u"Группа"_q, u"Group"_q);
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
		return Loc(u"Стикер"_q, u"Sticker"_q);
	} else if (document->isVideoMessage()) {
		return Loc(u"Видеосообщение (кружок)"_q, u"Video message (circle)"_q);
	} else if (document->isVoiceMessage()) {
		return Loc(u"Голосовое сообщение"_q, u"Voice message"_q);
	} else if (document->isAnimation() || document->isGifv()) {
		return u"GIF"_q;
	} else if (document->isVideoFile()) {
		return Loc(u"Видео"_q, u"Video"_q);
	} else if (document->isSong()) {
		return Loc(u"Аудио"_q, u"Audio"_q);
	} else if (document->isAudioFile()) {
		return Loc(u"Аудиофайл"_q, u"Audio file"_q);
	} else if (document->isImage()) {
		return Loc(u"Изображение"_q, u"Image"_q);
	}
	return Loc(u"Документ"_q, u"Document"_q);
}

[[nodiscard]] QString MediaKind(not_null<Data::Media*> media) {
	if (media->photo()) {
		return Loc(u"Фото"_q, u"Photo"_q);
	} else if (const auto document = media->document()) {
		return DocumentKind(document);
	} else if (media->poll()) {
		return Loc(u"Опрос"_q, u"Poll"_q);
	} else if (media->todolist()) {
		return Loc(u"Список задач"_q, u"Todo list"_q);
	} else if (media->webpage()) {
		return Loc(u"Веб-страница"_q, u"Web page"_q);
	} else if (media->location()) {
		return Loc(u"Геолокация"_q, u"Location"_q);
	} else if (media->sharedContact()) {
		return Loc(u"Контакт"_q, u"Contact"_q);
	} else if (media->call()) {
		return Loc(u"Звонок"_q, u"Call"_q);
	} else if (media->game()) {
		return Loc(u"Игра"_q, u"Game"_q);
	} else if (media->invoice()) {
		return Loc(u"Счёт"_q, u"Invoice"_q);
	} else if (media->gift()) {
		return Loc(u"Подарок"_q, u"Gift"_q);
	} else if (media->giveawayStart() || media->giveawayResults()) {
		return Loc(u"Розыгрыш"_q, u"Giveaway"_q);
	} else if (media->storyId()) {
		return Loc(u"История"_q, u"Story"_q);
	} else if (media->paper()) {
		return Loc(u"Обои"_q, u"Wallpaper"_q);
	}
	return Loc(u"Медиа"_q, u"Media"_q);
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
		AddField(fields, Loc(u"ID сообщения"_q, u"Message ID"_q),
			QString::number(item->id.bare));
		AddField(fields, Loc(u"Полный ID (peer:msg)"_q, u"Full ID (peer:msg)"_q),
			QString::number(item->fullId().peer.value)
				+ u':'
				+ QString::number(item->id.bare));
		AddField(fields, Loc(u"Чат"_q, u"Chat"_q), peer->name());
		AddField(fields, Loc(u"Тип чата"_q, u"Chat type"_q), PeerKind(peer));
		AddField(fields,
			Loc(u"ID чата (Telegram API)"_q, u"Chat ID (Telegram API)"_q),
			QString::number(peerBare));
		AddField(fields,
			Loc(u"ID чата (Bot API)"_q, u"Chat ID (Bot API)"_q),
			BotPeerId(peer));
		AddField(fields, Loc(u"Peer ID (raw)"_q, u"Peer ID (raw)"_q),
			QString::number(peer->id.value));
		AddField(fields, Loc(u"Отправитель"_q, u"Sender"_q),
			item->from()->name());
		AddField(fields, Loc(u"ID отправителя"_q, u"Sender ID"_q),
			QString::number(item->from()->id.value & PeerId::kChatTypeMask));
		if (const auto author = item->author(); author.get() != item->from().get()) {
			AddField(fields, Loc(u"Автор"_q, u"Author"_q), author->name());
		}
		if (const auto bot = item->viaBot()) {
			const auto name = bot->username().isEmpty()
				? bot->name()
				: (u'@' + bot->username());
			AddField(fields, Loc(u"Через бота"_q, u"Via bot"_q), name);
		}
		AddField(fields, Loc(u"Дата"_q, u"Date"_q),
			FormatDate(item->date()));
		if (const auto edited = item->Get<HistoryMessageEdited>();
			edited && edited->date) {
			AddField(fields, Loc(u"Изменено"_q, u"Edited"_q),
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
				from = Loc(u"Скрытый отправитель"_q, u"Hidden sender"_q);
			}
			AddField(fields, Loc(u"Переслано от"_q, u"Forwarded from"_q), from);
			if (forwarded->originalDate) {
				AddField(fields, Loc(u"Дата оригинала"_q, u"Original date"_q),
					FormatDate(forwarded->originalDate));
			}
			if (forwarded->originalId) {
				AddField(fields, Loc(u"ID оригинала"_q, u"Original ID"_q),
					QString::number(forwarded->originalId.bare));
			}
		}
		if (const auto replyId = item->replyToId()) {
			AddField(fields, Loc(u"Ответ на"_q, u"Reply to"_q),
				u'#' + QString::number(replyId.bare));
		}
		if (const auto topicId = item->topicRootId()) {
			AddField(fields, Loc(u"Тема"_q, u"Topic"_q),
				u'#' + QString::number(topicId.bare));
		}
		AddField(fields, Loc(u"Направление"_q, u"Direction"_q),
			item->out()
				? Loc(u"Исходящее"_q, u"Outgoing"_q)
				: Loc(u"Входящее"_q, u"Incoming"_q));
		auto kind = item->isService()
			? Loc(u"Служебное"_q, u"Service"_q)
			: item->isEphemeral()
			? Loc(u"Эфемерное"_q, u"Ephemeral"_q)
			: item->isRegular()
			? Loc(u"Обычное"_q, u"Regular"_q)
			: Loc(u"Локальное"_q, u"Local"_q);
		AddField(fields, Loc(u"Тип сообщения"_q, u"Message kind"_q), kind);

		auto flags = QStringList();
		if (item->isPinned()) {
			flags.push_back(Loc(u"закреплено"_q, u"pinned"_q));
		}
		if (item->isSilent()) {
			flags.push_back(Loc(u"без звука"_q, u"silent"_q));
		}
		if (item->isScheduled()) {
			flags.push_back(Loc(u"отложено"_q, u"scheduled"_q));
		}
		if (item->isPost()) {
			flags.push_back(Loc(u"пост"_q, u"post"_q));
		}
		if (item->isEphemeral()) {
			flags.push_back(Loc(u"эфемерное"_q, u"ephemeral"_q));
		}
		if (const auto media = item->media(); media && media->hasSpoiler()) {
			flags.push_back(Loc(u"спойлер"_q, u"spoiler"_q));
		}
		if (!flags.isEmpty()) {
			AddField(fields, Loc(u"Флаги"_q, u"Flags"_q),
				flags.join(u", "_q));
		}
		if (item->viewsCount() >= 0) {
			AddField(fields, Loc(u"Просмотры"_q, u"Views"_q),
				QString::number(item->viewsCount()));
		}
		if (item->repliesCount() >= 0) {
			AddField(fields, Loc(u"Ответы"_q, u"Replies"_q),
				QString::number(item->repliesCount()));
		}
		if (item->hasDirectLink()) {
			const auto link = item->history()->session().api()
				.exportDirectMessageLink(item, false);
			AddField(fields, Loc(u"Ссылка"_q, u"Link"_q), link);
		}
		if (item->ttlDestroyAt() > 0) {
			AddField(fields, Loc(u"Удаление"_q, u"Expires"_q),
				FormatDate(item->ttlDestroyAt()));
		}
		if (const auto media = item->media()) {
			if (media->ttlSeconds() > 0) {
				AddField(fields, Loc(u"TTL медиа"_q, u"Media TTL"_q),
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
			AddField(fields, Loc(u"Инлайн-кнопок"_q, u"Inline buttons"_q),
				QString::number(count));
		}
		if (!fields.empty()) {
			sections.push_back({ Loc(u"Основное"_q, u"General"_q),
				std::move(fields) });
		}
	}
	if (const auto media = item->media()) {
		auto fields = std::vector<Field>();
		AddField(fields, Loc(u"Тип медиа"_q, u"Media kind"_q),
			MediaKind(media));
		if (const auto photo = media->photo()) {
			AddField(fields, Loc(u"ID фото"_q, u"Photo ID"_q),
				QString::number(photo->id));
			const auto width = photo->width();
			const auto height = photo->height();
			if (width > 0 && height > 0) {
				AddField(fields, Loc(u"Размер"_q, u"Dimensions"_q),
					QString("%1 × %2").arg(width).arg(height));
			}
			if (const auto bytes = photo->imageByteSize(Data::PhotoSize::Large);
				bytes > 0) {
				AddField(fields, Loc(u"Размер файла"_q, u"File size"_q),
					QString::fromStdString(FormatBytes(
						std::uint64_t(bytes)))
						+ u" ("_q
						+ QString::number(bytes)
						+ u" B)"_q);
			}
		}
		if (const auto document = media->document()) {
			AddField(fields, Loc(u"ID документа"_q, u"Document ID"_q),
				QString::number(document->id));
			if (!document->filename().isEmpty()) {
				AddField(fields, Loc(u"Имя файла"_q, u"File name"_q),
					document->filename());
			}
			if (!document->mimeString().isEmpty()) {
				AddField(fields, u"MIME"_q, document->mimeString());
			}
			if (document->size > 0) {
				const auto size = std::uint64_t(document->size);
				AddField(fields, Loc(u"Размер файла"_q, u"File size"_q),
					QString::fromStdString(FormatBytes(size))
						+ u" ("_q
						+ QString::number(document->size)
						+ u" B)"_q);
			}
			if (document->dimensions.width() > 0
				&& document->dimensions.height() > 0) {
				AddField(fields, Loc(u"Разрешение"_q, u"Dimensions"_q),
					QString("%1 × %2")
						.arg(document->dimensions.width())
						.arg(document->dimensions.height()));
			}
			if (document->duration() > 0) {
				AddField(fields, Loc(u"Длительность"_q, u"Duration"_q),
					QString::fromStdString(FormatDuration(
						document->duration() / 1000)));
			}
		}
		if (const auto page = media->webpage()) {
			if (!page->title.isEmpty()) {
				AddField(fields, Loc(u"Заголовок"_q, u"Title"_q), page->title);
			}
			if (!page->url.isEmpty()) {
				AddField(fields, u"URL"_q, page->url);
			}
		}
		if (const auto contact = media->sharedContact()) {
			const auto name = (contact->firstName + u' ' + contact->lastName).trimmed();
			if (!name.isEmpty()) {
				AddField(fields, Loc(u"Имя"_q, u"Name"_q), name);
			}
			if (!contact->phoneNumber.isEmpty()) {
				AddField(fields, Loc(u"Телефон"_q, u"Phone"_q),
					contact->phoneNumber);
			}
		}
		if (!fields.empty()) {
			sections.push_back({ Loc(u"Медиа"_q, u"Media"_q),
				std::move(fields) });
		}
	}
	if (!text.text.isEmpty()) {
		auto fields = std::vector<Field>();
		AddField(fields, Loc(u"Длина"_q, u"Length"_q),
			QString::number(text.text.size())
				+ Loc(u" симв."_q, u" chars"_q));
		AddField(fields, Loc(u"Сущностей"_q, u"Entities"_q),
			QString::number(int(text.entities.size())));
		const auto truncated = QString::fromStdString(TruncateText(
		text.text.toStdString(),
			1500));
		AddField(fields, Loc(u"Текст"_q, u"Text"_q), truncated);
		sections.push_back({ Loc(u"Содержимое"_q, u"Content"_q),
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
	const auto title = Loc(u"Информация о сообщении"_q, u"Message info"_q);
	const auto copyAll = Loc(u"Скопировать всё"_q, u"Copy all"_q);
	const auto copied = Loc(u"Скопировано в буфер обмена"_q,
		u"Copied to clipboard"_q);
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
		Loc(u"Информация о сообщении"_q, u"Message info"_q),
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
