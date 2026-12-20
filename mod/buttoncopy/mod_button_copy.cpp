/*
This file is part of a custom tdesktop modification.
It is kept outside the official Telegram source tree.
*/
#include "mod/buttoncopy/mod_button_copy.h"

#include "history/history_item_components.h"
#include "history/history_item_reply_markup.h"
#include "iv/markdown/iv_markdown_prepare.h"
#include "iv/markdown/iv_markdown_prepare_serialize.h"
#include "lang/lang_instance.h"
#include "lang/lang_keys.h"
#include "ui/text/text_extended_data.h"
#include "ui/widgets/popup_menu.h"

#include "styles/style_menu_icons.h"
#include "styles/style_widgets.h"

#include <QtGui/QClipboard>
#include <QtGui/QGuiApplication>

#include <variant>

namespace Mod::ButtonCopy {
namespace {

using Type = HistoryMessageMarkupButton::Type;

[[nodiscard]] Logic::ButtonKind KindForType(Type type) {
	switch (type) {
	case Type::Callback:
	case Type::CallbackWithPassword:
		return Logic::ButtonKind::Callback;
	case Type::Url:
		return Logic::ButtonKind::Url;
	case Type::Auth:
		return Logic::ButtonKind::Auth;
	case Type::WebView:
		return Logic::ButtonKind::WebView;
	case Type::SimpleWebView:
		return Logic::ButtonKind::SimpleWebView;
	case Type::CopyText:
		return Logic::ButtonKind::CopyText;
	default:
		return Logic::ButtonKind::Other;
	}
}

void CopyToClipboard(const QString &text) {
	QGuiApplication::clipboard()->setText(text);
}

void AddMenuActions(
		Ui::PopupMenu *menu,
		const ButtonInfo &info,
		const QString &stockAction,
		const QString &stockText) {
	const auto actions = Logic::MenuActionsFor(
		info.kind,
		!info.data.isEmpty(),
		!stockAction.isEmpty());
	for (const auto action : actions) {
		auto label = QString();
		auto text = QString();
		switch (action) {
		case Logic::MenuAction::CopyName:
			label = Text(StringId::CopyName);
			text = info.title;
			break;
		case Logic::MenuAction::CopyCallback:
			label = Text(StringId::CopyCallback);
			text = info.data;
			break;
		case Logic::MenuAction::CopyLink:
			label = tr::lng_context_copy_link(tr::now);
			text = info.data;
			break;
		case Logic::MenuAction::CopyStock:
			label = stockAction;
			text = stockText;
			break;
		}
		if (label.isEmpty()) {
			continue;
		}
		menu->addAction(label, [text] { CopyToClipboard(text); }, &st::menuIconCopy);
	}
}

} // namespace

QString Text(StringId id) {
	const auto language = Logic::ResolveLanguage(
		Lang::GetInstance().id().toStdString());
	const auto russian = (language == Logic::Language::Russian);
	switch (id) {
	case StringId::CopyName:
		return russian ? u"Копировать название"_q : u"Copy name"_q;
	case StringId::CopyCallback:
		return russian ? u"Копировать callback"_q : u"Copy callback"_q;
	}
	return {};
}

ButtonInfo FromButton(
		const HistoryMessageMarkupButton &button,
		bool rich) {
	return {
		.title = button.text,
		.data = QString::fromUtf8(button.data),
		.kind = KindForType(button.type),
		.rich = rich,
		.valid = true,
	};
}

ButtonInfo FromInlineButtonData(QStringView data) {
	const auto parsed = Iv::Markdown::ParseInlineTextObjectEntity(data);
	if (!parsed || parsed->kind != Iv::Markdown::InlineTextObjectKind::Button) {
		return {};
	}
	const auto button = std::get_if<Iv::Markdown::InlineTextObjectButtonData>(
		&parsed->data);
	if (!button) {
		return {};
	}
	return {
		.title = button->label.text,
		.data = QString::fromUtf8(button->data),
		.kind = KindForType(button->type),
		.rich = true,
		.valid = true,
	};
}

ButtonInfo Resolve(const ClickHandlerPtr &link) {
	if (!link) {
		return {};
	}
	if (const auto provider = dynamic_cast<Provider*>(link.get())) {
		return provider->buttonInfo();
	}
	if (const auto reply = dynamic_cast<ReplyMarkupClickHandler*>(link.get())) {
		if (const auto button = reply->getButton()) {
			return FromButton(*button, false);
		}
		return {};
	}
	if (const auto custom = dynamic_cast<Ui::Text::CustomEmojiClickHandler*>(
			link.get())) {
		return FromInlineButtonData(custom->entityData());
	}
	return {};
}

bool IsButtonLink(const ClickHandlerPtr &link) {
	return Resolve(link).valid;
}

bool IsRichCallbackButton(const ClickHandlerPtr &link) {
	const auto info = Resolve(link);
	return info.valid && Logic::IsRichCallbackMenu(info.rich, info.kind);
}

bool AddContextActions(Ui::PopupMenu *menu, const ClickHandlerPtr &link) {
	if (!menu) {
		return false;
	}
	const auto info = Resolve(link);
	if (!info.valid) {
		return false;
	}
	AddMenuActions(
		menu,
		info,
		link->copyToClipboardContextItemText(),
		link->copyToClipboardText());
	return true;
}

bool ShowRichCallbackMenu(
		QWidget *parent,
		base::unique_qptr<Ui::PopupMenu> &menu,
		const ClickHandlerPtr &link,
		QPoint globalPos) {
	if (!parent || !IsRichCallbackButton(link)) {
		return false;
	}
	const auto info = Resolve(link);
	auto created = base::make_unique_q<Ui::PopupMenu>(
		parent,
		st::popupMenuWithIcons);
	AddMenuActions(created.get(), info, QString(), QString());
	menu = std::move(created);
	if (!menu) {
		return false;
	}
	menu->popup(globalPos);
	return true;
}

} // namespace Mod::ButtonCopy
