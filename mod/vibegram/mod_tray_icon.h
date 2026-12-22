#pragma once

#include <QtCore/QString>
#include <QtGui/QImage>
#include <QtGui/QPainter>
#include <QtGui/QPainterPath>

namespace Mod::VibeGram {

[[nodiscard]] inline QString TrayToolTip(int unread) {
	const auto name = u"Furrygram Desktop"_q;
	return (unread > 0)
		? u"%1 (%2)"_q.arg(name).arg(unread)
		: name;
}

[[nodiscard]] inline QString TrayMenuText(QString text) {
	return text.replace(u"Telegram"_q, u"FurryGram"_q);
}

[[nodiscard]] inline QImage TrayPlane(int size, bool darkTaskbar) {
	auto result = QImage(size, size, QImage::Format_ARGB32_Premultiplied);
	result.fill(Qt::transparent);
	auto plane = QPainterPath();
	plane.moveTo(82, 231);
	plane.cubicTo(175, 191, 300, 138, 390, 102);
	plane.cubicTo(417, 91, 433, 104, 427, 136);
	plane.cubicTo(415, 212, 398, 311, 381, 390);
	plane.cubicTo(375, 418, 358, 425, 335, 410);
	plane.cubicTo(302, 388, 259, 359, 226, 336);
	plane.cubicTo(210, 325, 210, 314, 225, 299);
	plane.cubicTo(257, 268, 302, 226, 338, 188);
	plane.cubicTo(346, 179, 339, 171, 326, 180);
	plane.cubicTo(281, 208, 228, 244, 181, 275);
	plane.cubicTo(167, 284, 153, 285, 139, 281);
	plane.cubicTo(118, 275, 96, 268, 79, 262);
	plane.cubicTo(59, 255, 59, 241, 82, 231);
	auto painter = QPainter(&result);
	painter.setRenderHint(QPainter::Antialiasing);
	painter.translate(size / 2., size / 2.);
	painter.scale(size / 413., size / 413.);
	painter.translate(-245, -258);
	painter.fillPath(plane, darkTaskbar
		? QColor(244, 199, 224)
		: QColor(142, 50, 103));
	painter.end();
	return result;
}

} // namespace Mod::VibeGram
