/*
This file is part of a custom tdesktop modification.
It is kept outside the official Telegram source tree.
*/
#pragma once

#include <QtCore/QString>

namespace Mod::Brand {

[[nodiscard]] inline const QString &Name() {
	static const auto value = u"FurryGram"_q;
	return value;
}

[[nodiscard]] inline const QString &DesktopName() {
	static const auto value = Name() + u" Desktop"_q;
	return value;
}

[[nodiscard]] inline QString Tooltip(int unread) {
	return (unread > 0)
		? u"%1 (%2)"_q.arg(DesktopName()).arg(unread)
		: DesktopName();
}

[[nodiscard]] inline QString ReplaceLegacyName(QString text) {
	text.replace(u"Telegram"_q, Name());
	return text;
}

[[nodiscard]] inline QString ReplaceLegacyDesktopName(QString text) {
	text.replace(u"Telegram Desktop"_q, DesktopName());
	return text;
}

[[nodiscard]] inline QString ShortcutFileName() {
	return Name() + u".lnk"_q;
}

void EnsureAppShortcut();

} // namespace Mod::Brand
