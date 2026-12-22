#include "mod/linkcleaner/mod_link_cleaner.h"

#include "mod/linkcleaner/mod_link_cleaner_logic.h"
#include "mod/storage/mod_storage_qt.h"
#include "ui/widgets/fields/input_field.h"
#include "ui/text/text_entity.h"
#include "ui/text/text_html_tags.h"

#include <QtCore/QMimeData>
#include <QtCore/QUrl>
#include <QtGui/QClipboard>
#include <QtGui/QGuiApplication>
#include <QtGui/QTextCursor>

namespace Mod::LinkCleaner {
namespace {

bool &Setting() {
	static auto enabled = Storage::ConfigBool(u"links.clean_tracking"_q, false);
	return enabled;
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
	cursor.insertText(original.left(offset) + output + original.mid(offset + text.size()));
	field->ensureCursorVisible();
	return true;
}

} // namespace Mod::LinkCleaner
