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
	const auto revision = selection.document()->revision();
	const auto document = QPointer<QTextDocument>(selection.document());
	const auto guard = QPointer<Ui::InputField>(field);
	crl::on_main(field, [=] {
		if (!guard || !document || !guard->isVisible()
			|| guard->document().get() != document.data()
			|| document->revision() != revision) {
			return;
		}
		// Choose the nearest containing chat surface with space above the
		// composer. Avoid parenting to the field itself (which clips to it).
		auto parent = guard->parentWidget();
		while (parent && guard->mapTo(parent, QPoint()).y()
				< style::ConvertScale(68)) {
			parent = parent->parentWidget();
		}
		if (!parent) return;
		const auto top = guard->mapTo(parent, QPoint()).y();
		const auto bottomOffset = parent->height() - top
			+ style::ConvertScale(6);
		using WeakToast = base::weak_ptr<Ui::Toast::Instance>;
		const auto toast = std::make_shared<WeakToast>();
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
				if (button != Qt::LeftButton) return false;
				if (const auto strong = toast->get()) {
					strong->hideAnimated();
				}
				// Don't replace anything if the draft has been edited,
				// sent, switched to another chat or otherwise changed.
				if (!guard || !document || !guard->isVisible()
					|| guard->document().get() != document.data()
					|| document->revision() != revision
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
			guard->changes() | rpl::on_next([toast] {
				if (const auto strong = toast->get()) strong->hideAnimated();
			}, strong->widget()->lifetime());
		}
	});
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
	if (!Enabled() || !data->hasText() || data->hasImage()
		|| data->hasFormat(TextUtilities::TagsTextMimeType())
		|| data->hasFormat(TextUtilities::TagsMimeType())) {
		return false;
	}
	// A drop is also routed through the MIME hook; leave drops alone.
	if (data != QGuiApplication::clipboard()->mimeData()) {
		return false;
	}
	const auto original = data->text();
	const auto text = original.trimmed();
	if (text.isEmpty() || text.size() > 16384) return false;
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
	// Browsers sometimes provide a redundant HTML anchor along with the plain
	// URL. Accept it only if it represents exactly the same visible URL;
	// never flatten formatted text or a link with a different hidden target.
	if (data->hasHtml()) {
		const auto modifiers = QGuiApplication::keyboardModifiers();
		const auto plain = (modifiers & Qt::ControlModifier)
			&& (modifiers & Qt::ShiftModifier);
		if (!plain) {
			const auto parsed = TextUtilities::TextWithTagsFromHtml(data->html());
			if (!parsed || parsed->text.trimmed() != text) return false;
			const auto &tags = parsed->tags;
			if (!tags.isEmpty() && (tags.size() != 1 || tags.front().offset != 0
				|| tags.front().length != parsed->text.size()
				|| tags.front().id != text)) return false;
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
	field->ensureCursorVisible();
	ShowRestoreToast(field, from, till, original);
	return true;
}

} // namespace Mod::LinkCleaner
