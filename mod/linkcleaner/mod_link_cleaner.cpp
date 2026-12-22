#include "mod/linkcleaner/mod_link_cleaner.h"

#include "mod/linkcleaner/mod_link_cleaner_logic.h"
#include "mod/storage/mod_storage_qt.h"
#include "mod/localization/mod_localization.h"
#include "lang/lang_keys.h"
#include "ui/toast/toast.h"
#include <crl/crl_async.h>
#include "ui/widgets/fields/input_field.h"
#include "ui/text/text_entity.h"
#include "ui/text/text_html_tags.h"

#include <QtCore/QMimeData>
#include <QtCore/QPointer>
#include <QtCore/QUrl>
#include <QtGui/QClipboard>
#include <QtGui/QGuiApplication>
#include <QtGui/QTextCursor>
#include <QtGui/QTextDocument>
#include <algorithm>
#include <memory>

namespace Mod::LinkCleaner {
namespace {

bool &Setting() {
	static auto enabled = Storage::ConfigBool(u"links.clean_tracking"_q, false);
	return enabled;
}

void ShowRestoreToast(
		Ui::InputField *field,
		int from,
		int till,
		const QString &original) {
	if (from >= till) return;
	auto selection = field->textCursor();
	selection.setPosition(from);
	selection.setPosition(till, QTextCursor::KeepAnchor);
	const auto expected = selection.selectedText();
	const auto draft = selection.document()->toPlainText();
	const auto document = QPointer<QTextDocument>(selection.document());
	const auto guard = QPointer<Ui::InputField>(field);
	crl::on_main(field, [=] {
		if (!guard || !document || !guard->isVisible()
			|| guard->document().get() != document.data()
			|| document->toPlainText() != draft) {
			return;
		}
		// Choose the nearest containing chat surface with space above the
		// composer. Avoid parenting to the field itself (which clips to it).
		auto parent = guard->parentWidget();
		while (parent && guard->mapTo(parent, QPoint()).y()
				< style::ConvertScale(68)) {
			parent = parent->parentWidget();
		}
		if (!parent) parent = guard->window();
		if (!parent) return;
		const auto top = guard->mapTo(parent, QPoint()).y();
		const auto bottomOffset = std::clamp(parent->height() - top
			+ style::ConvertScale(6), 0,
			std::max(0, parent->height() - style::ConvertScale(52)));
		using WeakToast = base::weak_ptr<Ui::Toast::Instance>;
		const auto toast = std::make_shared<WeakToast>();
		const auto active = std::make_shared<bool>(true);
		const auto russian = Localization::Russian();
		auto label = TextWithEntities{ russian
			? u"Ссылка очищена  ·  "_q
			: u"Link cleaned  ·  "_q };
		label.append(tr::link(tr::semibold(russian
			? u"Вернуть оригинал"_q
			: u"Restore original"_q)));
		*toast = Ui::Toast::Show(parent, {
			.text = std::move(label),
			.filter = [=](const ClickHandlerPtr &, Qt::MouseButton button) {
				if (button != Qt::LeftButton || !*active) return false;
				*active = false;
				if (const auto strong = toast->get()) {
					strong->hideAnimated();
				}
				// Don't replace anything if the draft has been edited,
				// sent, switched to another chat or otherwise changed.
				if (!guard || !document || !guard->isVisible()
					|| guard->document().get() != document.data()
					|| document->toPlainText() != draft
					|| till >= document->characterCount()) {
					return false;
				}
				auto cursor = guard->textCursor();
				cursor.setPosition(from);
				cursor.setPosition(till, QTextCursor::KeepAnchor);
				if (cursor.selectedText() != expected) return false;
				cursor.insertText(original);
				guard->setTextCursor(cursor);
				guard->ensureCursorVisible();
				return false;
			},
			.maxlines = 2,
			.attach = RectPart::Bottom,
			.addToAttachSide = rpl::single(bottomOffset),
			.duration = crl::time(5000),
		});
		if (const auto strong = toast->get()) {
			strong->widget()->raise();
			guard->changes() | rpl::on_next([=] {
				// Telegram can normalize formatting after insertion, without
				// actually changing the draft. Keep the action in that case.
				if (!document || document->toPlainText() != draft) {
					*active = false;
					if (const auto strong = toast->get()) strong->hideAnimated();
				}
			}, strong->widget()->lifetime());
		}
	});
}

bool DirectLinkTags(const TextWithTags &marked, const QString &text) {
	if (marked.text.trimmed() != text) return false;
	if (marked.tags.isEmpty()) return true;
	// Never flatten a label pointing to a different, hidden destination.
	if (marked.tags.size() != 1) return false;
	const auto &tag = marked.tags.front();
	const auto offset = marked.text.indexOf(text);
	return tag.offset == offset
		&& tag.length == text.size()
		&& QUrl(tag.id, QUrl::StrictMode) == QUrl(text, QUrl::StrictMode);
}

} // namespace

bool Enabled() {
	return Setting();
}

void SetEnabled(bool enabled) {
	Setting() = enabled;
	(void)Storage::ConfigSet(u"links.clean_tracking"_q, enabled);
}

bool TryPaste(Ui::InputField *field, const QMimeData *data) {
	if (!Enabled() || data->hasImage()) return false;
	const auto urls = data->urls();
	if (urls.size() > 1 || (!urls.isEmpty() && urls.front().isLocalFile())) {
		return false;
	}
	if (!data->hasText() && urls.isEmpty()) return false;
	const auto original = data->hasText()
		? data->text()
		: urls.front().toString(QUrl::FullyEncoded);
	const auto text = original.trimmed();
	// Native Qt may return a different QMimeData proxy for the same
	// clipboard. Compare the plain payload as well as object identity.
	const auto clipboard = QGuiApplication::clipboard()->mimeData();
	if (!clipboard || (data != clipboard && clipboard->text() != original)) {
		return false;
	}
	// Keep existing large-paste and attachment workflows intact.
	if (text.isEmpty() || original.size() + field->getTextWithTags().text.size() > 4096) {
		return false;
	}
	for (const auto ch : text) {
		if (ch.isSpace() || ch.isNull()) return false;
	}
	// Validate without serializing the QUrl: re-encoding could invalidate
	// unrelated parameters or change the user's original path.
	const auto url = QUrl(text, QUrl::StrictMode);
	if (!url.isValid() || url.host().isEmpty() || !url.userInfo().isEmpty()
		|| (url.scheme() != u"http"_q && url.scheme() != u"https"_q)) {
		return false;
	}
	if (!urls.isEmpty() && urls.front() != url) return false;
	const auto modifiers = QGuiApplication::keyboardModifiers();
	const auto plain = (modifiers & Qt::ControlModifier)
		&& (modifiers & Qt::ShiftModifier);
	if (!plain) {
		// Native Telegram clipboard carries rich tags and HTML. A full
		// visible URL whose target equals itself is still a normal link.
		const auto textMime = TextUtilities::TagsTextMimeType();
		const auto tagsMime = TextUtilities::TagsMimeType();
		if (data->hasFormat(textMime) || data->hasFormat(tagsMime)) {
			if (!data->hasFormat(textMime) || !data->hasFormat(tagsMime)) {
				return false;
			}
			const auto tagged = QString::fromUtf8(data->data(textMime));
			const auto bytes = data->data(tagsMime);
			const auto tags = TextUtilities::DeserializeTags(bytes, tagged.size());
			if (TextUtilities::SerializeTags(tags) != bytes
				|| !DirectLinkTags({ tagged, tags }, text)) return false;
		} else if (data->hasHtml()) {
			const auto html = data->html();
			const auto parsed = TextUtilities::TextWithTagsFromHtml(html);
			// The HTML parser deliberately returns nullopt when there
			// are no tags: plain browser URLs must not be rejected.
			const auto marked = parsed
				? *parsed
				: TextUtilities::TextWithTagsFromHtmlFragment(html);
			if (!DirectLinkTags(marked, text)) return false;
		}
	}
	const auto input = text.toUtf8();
	const auto cleaned = Logic::Clean(std::string_view(input.constData(), static_cast<size_t>(input.size())));
	const auto output = QString::fromUtf8(cleaned.data(), cleaned.size());
	if (output == text) return false;
	const auto offset = original.indexOf(text);
	auto cursor = field->textCursor();
	const auto from = cursor.selectionStart();
	cursor.insertText(original.left(offset) + output + original.mid(offset + text.size()));
	const auto till = cursor.position();
	field->setTextCursor(cursor);
	field->ensureCursorVisible();
	ShowRestoreToast(field, from, till, original);
	return true;
}

} // namespace Mod::LinkCleaner
