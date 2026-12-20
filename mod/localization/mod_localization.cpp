/*
This file is part of a custom tdesktop modification.
It is kept outside the official Telegram source tree.
*/
#include "mod/localization/mod_localization.h"

#include "lang/lang_instance.h"

#include <cctype>

namespace Mod::Localization {

const Translation &TranslationFor(String id) {
	const auto index = static_cast<int>(id);
	static_assert(static_cast<int>(String::Count) > 0);
	return kTranslations[index];
}

Language ResolveLanguage(std::string_view languageId) {
	auto normalized = std::string();
	normalized.reserve(languageId.size());
	for (const auto ch : languageId) {
		normalized.push_back(static_cast<char>(
			std::tolower(static_cast<unsigned char>(ch))));
	}
	if (normalized == "ru"
		|| normalized.starts_with("ru-")
		|| normalized.starts_with("ru_")) {
		return Language::Russian;
	}
	return Language::English;
}

bool Russian() {
	return ResolveLanguage(Lang::GetInstance().id().toStdString())
		== Language::Russian;
}

QString Tr(String id) {
	const auto &translation = TranslationFor(id);
	return QString::fromUtf16(
		Russian() ? translation.russian : translation.english);
}

} // namespace Mod::Localization
