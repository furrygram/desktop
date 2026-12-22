/*
This file is part of a custom tdesktop modification.
It is kept outside the official Telegram source tree.

Cleanup UI is deliberately kept in its own module. Its layout follows
Telegram Android's CacheControlActivity + DialogCacheBottomSheet: storage
donut chart, colored category checkboxes sorted by size, a blue clear button,
and a category screen with the same diagram and file selection.
*/
#include "mod/msghistorycleanup/mod_history_cleanup.h"

#include "mod/localization/mod_localization.h"
#include "mod/msghistory/mod_msg_history.h"
#include "mod/vibegram/mod_vibegram.h"

#include "base/unixtime.h"
#include "lang/lang_keys.h"
#include "settings/settings_builder.h"
#include "settings/settings_common.h"
#include "settings/settings_common_session.h"
#include "ui/boxes/confirm_box.h"
#include "ui/effects/animated_string.h"
#include "ui/effects/animations.h"
#include "ui/effects/ripple_animation.h"
#include "ui/layers/generic_box.h"
#include "ui/painter.h"
#include "ui/rect.h"
#include "ui/ui_utility.h"
#include "ui/text/format_values.h"
#include "ui/text/text_utilities.h"
#include "ui/vertical_list.h"
#include "ui/widgets/buttons.h"
#include "ui/widgets/checkbox.h"
#include "ui/widgets/labels.h"
#include "ui/wrap/vertical_layout.h"
#include "window/window_session_controller.h"

#include "styles/style_boxes.h"
#include "styles/style_layers.h"
#include "styles/style_menu_icons.h"
#include "styles/style_settings.h"
#include "styles/style_settings_local_storage.h"

#include <QtCore/QDateTime>
#include <QtGui/QCursor>
#include <QtGui/QPainter>

#include <algorithm>
#include <cmath>
#include <optional>

namespace Mod::MessageHistoryCleanup {
namespace {

using Logic::Category;
using Logic::Item;
using Logic::Usage;

constexpr auto kTelegramBlue = 0x229af0;
constexpr auto kCategoryRowHeight = 50;
constexpr auto kBackRowHeight = 44;

[[nodiscard]] std::u16string ToU16(const QString &value) {
	const auto data = reinterpret_cast<const char16_t*>(value.utf16());
	return std::u16string(data, std::size_t(value.size()));
}

[[nodiscard]] QString FromU16(const std::u16string &value) {
	return QString(
		reinterpret_cast<const QChar*>(value.data()),
		int(value.size()));
}

[[nodiscard]] QColor CategoryColor(Category category) {
	// Telegram Android ThemeColors.statisticChartLine_* palette.
	switch (category) {
	case Category::Photos:
		return QColor(0x58, 0xa8, 0xed); // lightblue
	case Category::Videos:
		return QColor(0x32, 0x7f, 0xe5); // blue
	case Category::VideoMessages:
		return QColor(0xe0, 0x53, 0x56); // red
	case Category::Voice:
		return QColor(0x8f, 0xcf, 0x39); // lightgreen
	case Category::Files:
		return QColor(0x61, 0xc7, 0x52); // green
	case Category::Gif:
		return QColor(0x40, 0xd0, 0xca); // cyan
	case Category::Stickers:
		return QColor(0xf2, 0x8c, 0x39); // orange
	case Category::Audio:
		return QColor(0x9f, 0x79, 0xe8); // purple
	case Category::Other:
	case Category::Count:
		return QColor(0xeb, 0xa5, 0x2d); // golden
	}
	return QColor(0xeb, 0xa5, 0x2d);
}

[[nodiscard]] QString CategoryTitle(Category category) {
	using String = Localization::String;
	switch (category) {
	case Category::Photos:
		return Localization::Tr(String::CleanupCategoryPhotos);
	case Category::Videos:
		return Localization::Tr(String::CleanupCategoryVideos);
	case Category::VideoMessages:
		return Localization::Tr(String::CleanupCategoryVideoMessages);
	case Category::Voice:
		return Localization::Tr(String::CleanupCategoryVoice);
	case Category::Files:
		return Localization::Tr(String::CleanupCategoryFiles);
	case Category::Gif:
		return Localization::Tr(String::CleanupCategoryGif);
	case Category::Stickers:
		return Localization::Tr(String::CleanupCategoryStickers);
	case Category::Audio:
		return Localization::Tr(String::CleanupCategoryAudio);
	case Category::Other:
	case Category::Count:
		return Localization::Tr(String::CleanupCategoryOther);
	}
	return Localization::Tr(String::CleanupCategoryOther);
}

[[nodiscard]] QString FormatPercent(
		std::uint64_t part,
		std::uint64_t total) {
	if (total == 0 || part == 0) {
		return QString();
	}
	const auto ratio = part / double(total);
	if (ratio < 0.001) {
		return u"<0.1%"_q;
	}
	const auto percent = int(std::round(ratio * 100.));
	return (percent <= 0)
		? u"<1%"_q
		: (QString::number(percent) + '%');
}

[[nodiscard]] QString FormatDate(std::uint32_t timestamp) {
	if (!timestamp) {
		return QString();
	}
	return QLocale().toString(
		base::unixtime::parse(TimeId(timestamp)),
		QLocale::ShortFormat);
}

[[nodiscard]] QString PreviewText(const std::u16string &text, int limit = 64) {
	auto result = FromU16(text).simplified();
	if (result.isEmpty()) {
		return QString();
	}
	if (result.size() > limit) {
		result = result.left(limit - 1).trimmed() + u"…"_q;
	}
	return result;
}

[[nodiscard]] QString RecordTitle(const Item &item) {
	const auto &record = item.record;
	if (!record.media.fileName.empty()) {
		auto name = FromU16(record.media.fileName);
		if (name.size() > 42) {
			name = name.left(40) + u"…"_q;
		}
		return name;
	}
	if (record.media.kind != Logic::History::MediaKind::None) {
		const auto label = Mod::MessageHistory::MediaKindLabel(
			record.media.kind);
		if (!label.isEmpty()) {
			return label;
		}
	}
	if (!record.text.empty()) {
		const auto preview = PreviewText(record.text);
		if (!preview.isEmpty()) {
			return preview;
		}
	}
	return Localization::Tr(Localization::String::CleanupMessage);
}

[[nodiscard]] QString RecordSubtitle(const Item &item) {
	const auto &record = item.record;
	const auto kind = (record.kind == Logic::History::Kind::Deleted)
		? Localization::Tr(Localization::String::CleanupDeletedMessage)
		: Localization::Tr(Localization::String::CleanupEditedVersion);
	const auto timestamp = record.editDate ? record.editDate : record.date;
	const auto date = FormatDate(timestamp);
	auto result = kind;
	if (!date.isEmpty()) {
		result += u" · "_q + date;
	}
	const auto hasMedia = (record.media.kind
		!= Logic::History::MediaKind::None);
	const auto preview = hasMedia ? PreviewText(record.text, 48) : QString();
	if (!preview.isEmpty()) {
		result += u" · "_q + preview;
	} else if (hasMedia && record.text.empty()) {
		result += u" · "_q
			+ Localization::Tr(Localization::String::CleanupNoText);
	}
	return result;
}

[[nodiscard]] QString ItemSizeText(const Item &item) {
	return FormatBytes(item.databaseBytes + item.fileBytes);
}

class CenteredLabel final : public Ui::RpWidget {
public:
	CenteredLabel(
		QWidget *parent,
		const style::font &font,
		QColor color,
		QString text)
	: RpWidget(parent)
	, _font(font)
	, _color(color)
	, _text(std::move(text)) {
		setAttribute(Qt::WA_TransparentForMouseEvents);
	}

protected:
	int resizeGetHeight(int newWidth) override {
		return _font->height;
	}

	void paintEvent(QPaintEvent *e) override {
		auto p = QPainter(this);
		p.setFont(_font);
		p.setPen(_color);
		p.drawText(
			rect(),
			Qt::AlignCenter,
			_font->elided(_text, width()));
	}

private:
	const style::font &_font;
	QColor _color;
	QString _text;
};

class DonutChart final : public Ui::RpWidget {
public:
	struct Slice {
		QColor color;
		std::uint64_t bytes = 0;
	};

	explicit DonutChart(QWidget *parent)
	: RpWidget(parent) {
		_appear.start(
			[=] { update(); },
			0.,
			1.,
			520,
			anim::easeOutQuint);
	}

	void setSlices(std::vector<Slice> slices) {
		_slices = std::move(slices);
		_total = 0;
		for (const auto &slice : _slices) {
			_total += slice.bytes;
		}
		_appear.start(
			[=] { update(); },
			0.,
			1.,
			480,
			anim::easeOutQuint);
		update();
	}

protected:
	int resizeGetHeight(int newWidth) override {
		return st::localStorageChartHeight;
	}

	void paintEvent(QPaintEvent *e) override {
		auto p = QPainter(this);
		auto hq = PainterHighQualityEnabler(p);

		const auto appear = _appear.value(1.);
		const auto center = QPointF(width() / 2., height() / 2.);
		const auto outer = st::localStorageChartDiameter / 2.;
		const auto thickness = float64(st::localStorageChartThickness);
		const auto middle = outer - thickness / 2.;

		auto background = QPen(st::windowBgOver->c);
		background.setWidthF(thickness);
		background.setCapStyle(Qt::FlatCap);
		p.setPen(background);
		p.setBrush(Qt::NoBrush);
		p.drawEllipse(center, middle, middle);

		auto visible = std::vector<Slice>();
		visible.reserve(_slices.size());
		for (const auto &slice : _slices) {
			if (slice.bytes > 0) {
				visible.push_back(slice);
			}
		}

		if (!visible.empty() && _total > 0) {
			auto weights = std::vector<double>();
			weights.reserve(visible.size());
			auto sum = 0.;
			for (const auto &slice : visible) {
				const auto raw = slice.bytes / double(_total);
				const auto weight = std::max(raw, 0.02);
				weights.push_back(weight);
				sum += weight;
			}
			for (auto &weight : weights) {
				weight /= sum;
			}

			const auto count = int(visible.size());
			const auto gap = (count > 1) ? 2. : 0.;
			const auto sweep = (360. - gap * count) * appear;
			auto start = -90.;
			for (auto i = 0; i != count; ++i) {
				const auto span = weights[i] * sweep;
				const auto &slice = visible[i];
				auto pen = QPen(slice.color);
				pen.setWidthF(thickness);
				pen.setCapStyle(Qt::FlatCap);
				p.setPen(pen);
				const auto rect = QRectF(
					center.x() - middle,
					center.y() - middle,
					middle * 2.,
					middle * 2.);
				p.drawArc(
					rect,
					int(std::round(start * 16.)),
					int(std::round(span * 16.)));

				const auto fraction = slice.bytes / double(_total);
				if (fraction >= 0.055 && appear > 0.7) {
					const auto midAngle = (start + span / 2.)
						* M_PI / 180.;
					const auto point = QPointF(
						center.x() + middle * std::cos(midAngle),
						center.y() + middle * std::sin(midAngle));
					const auto text = QString::number(
						int(std::round(fraction * 100.))) + '%';
					const auto font = st::localStorageChartPercentFont;
					p.setOpacity((appear - 0.7) / 0.3);
					p.setFont(font);
					p.setPen(QColor(255, 255, 255));
					const auto textWidth = font->width(text);
					p.drawText(
						QRectF(
							point.x() - textWidth,
							point.y() - font->height,
							textWidth * 2.,
							font->height * 2.),
						Qt::AlignCenter,
						text);
					p.setOpacity(1.);
				}
				start += span + gap;
			}
		}

		const auto text = FormatBytes(_total);
		const auto space = text.lastIndexOf(' ');
		const auto number = (space > 0) ? text.left(space) : text;
		const auto unit = (space > 0) ? text.mid(space + 1) : QString();
		const auto sizeFont = st::localStorageChartSizeFont;
		const auto unitFont = st::localStorageChartUnitFont;
		const auto blockHeight = sizeFont->height
			+ (unit.isEmpty() ? 0 : unitFont->height);
		const auto top = (height() - blockHeight) / 2;

		p.setOpacity(appear);
		p.setFont(sizeFont);
		p.setPen(st::windowBoldFg->c);
		p.drawText(
			QRect(0, top, width(), sizeFont->height),
			Qt::AlignCenter,
			number);
		if (!unit.isEmpty()) {
			p.setFont(unitFont);
			p.setPen(st::windowSubTextFg->c);
			p.drawText(
				QRect(0, top + sizeFont->height, width(), unitFont->height),
				Qt::AlignCenter,
				unit);
		}
		p.setOpacity(1.);
	}

private:
	std::vector<Slice> _slices;
	std::uint64_t _total = 0;
	Ui::Animations::Simple _appear;
};

class CategoryRow final : public Ui::RippleButton {
public:
	CategoryRow(
		QWidget *parent,
		const QString &title,
		Category category,
		bool checked,
		bool openable)
	: RippleButton(parent, st::defaultRippleAnimation)
	, _checkColor([=] { return CategoryColor(category); })
	, _checkStyle(st::localStorageCategoryCheck)
	, _check(_checkStyle, checked, [=] { update(); })
	, _name(this, title, st::localStorageCategoryName)
	, _percent(this, QString(), st::localStorageCategoryPercent)
	, _size(this, QString(), st::localStorageCategorySize)
	, _openable(openable) {
		_checkStyle.toggledFg = _checkColor.color();
		_name->setAttribute(Qt::WA_TransparentForMouseEvents);
		_percent->setAttribute(Qt::WA_TransparentForMouseEvents);
		_size->setAttribute(Qt::WA_TransparentForMouseEvents);
		setClickedCallback([=] {
			if (_openable
				&& !checkRect().contains(mapFromGlobal(QCursor::pos()))) {
				_openRequests.fire({});
				return;
			}
			const auto value = !_check.checked();
			_check.setChecked(value, anim::type::normal);
			_checkedChanges.fire_copy(value);
		});
	}

	[[nodiscard]] bool checked() const {
		return _check.checked();
	}

	void setChecked(bool checked) {
		_check.setChecked(checked, anim::type::normal);
	}

	rpl::producer<bool> checkedChanges() const {
		return _checkedChanges.events();
	}

	rpl::producer<> openRequests() const {
		return _openRequests.events();
	}

	void setPercentText(const QString &text) {
		_hasPercent = !text.isEmpty();
		_percent->setText(text);
		_percent->setVisible(_hasPercent);
		resizeToWidth(width());
	}

	void setSizeText(const QString &text) {
		_size->setText(text);
		resizeToWidth(width());
	}

protected:
	int resizeGetHeight(int newWidth) override {
		const auto height = kCategoryRowHeight;
		const auto pad = st::localStorageCategoryPadding;
		const auto checkSize = _check.getSize();
		const auto left = pad.left()
			+ checkSize.width()
			+ st::localStorageCategoryCheckSkip;
		const auto right = pad.right() + (_openable ? 18 : 0);

		_size->resizeToWidth(std::min(_size->textMaxWidth(), newWidth));
		_size->moveToRight(right, (height - _size->height()) / 2, newWidth);

		_percent->resizeToWidth(_percent->textMaxWidth());
		_percent->setVisible(_hasPercent);
		const auto percentWidth = _hasPercent
			? (_percent->width() + st::localStorageCategoryPercentSkip)
			: 0;
		const auto available = std::max(
			_size->x() - st::localStorageCategoryPercentSkip
				- percentWidth - left,
			0);
		_name->resizeToWidth(std::min(_name->textMaxWidth(), available));
		_name->moveToLeft(left, (height - _name->height()) / 2, newWidth);
		if (_hasPercent) {
			_percent->moveToLeft(
				left + _name->width() + st::localStorageCategoryPercentSkip,
				(height - _percent->height()) / 2,
				newWidth);
		}
		return height;
	}

	void paintEvent(QPaintEvent *e) override {
		auto p = QPainter(this);
		paintRipple(p, 0, 0);
		const auto pad = st::localStorageCategoryPadding;
		const auto checkSize = _check.getSize();
		_check.paint(
			p,
			pad.left(),
			(height() - checkSize.height()) / 2,
			width());
		if (_openable) {
			const auto right = width() - pad.right() - 4;
			const auto centerY = height() / 2;
			auto pen = QPen(st::windowSubTextFg->c);
			pen.setWidthF(1.6);
			pen.setCapStyle(Qt::RoundCap);
			pen.setJoinStyle(Qt::RoundJoin);
			p.setPen(pen);
			p.drawLine(
				QPointF(right - 3, centerY - 5),
				QPointF(right + 2, centerY));
			p.drawLine(
				QPointF(right + 2, centerY),
				QPointF(right - 3, centerY + 5));
		}
		auto divider = QColor(st::windowBgOver->c);
		divider.setAlpha(140);
		const auto left = pad.left()
			+ checkSize.width()
			+ st::localStorageCategoryCheckSkip;
		p.fillRect(
			QRect(left, height() - 1, width() - left - pad.right(), 1),
			divider);
	}

	QImage prepareRippleMask() const override {
		return Ui::RippleAnimation::RectMask(size());
	}

	QPoint prepareRippleStartPosition() const override {
		return mapFromGlobal(QCursor::pos());
	}

private:
	[[nodiscard]] QRect checkRect() const {
		const auto pad = st::localStorageCategoryPadding;
		const auto checkSize = _check.getSize();
		return QRect(
			QPoint(pad.left() - 8, 0),
			QSize(checkSize.width() + 16, height()));
	}

	style::complex_color _checkColor;
	style::Check _checkStyle;
	Ui::RoundCheckView _check;
	object_ptr<Ui::FlatLabel> _name;
	object_ptr<Ui::FlatLabel> _percent;
	object_ptr<Ui::FlatLabel> _size;
	rpl::event_stream<bool> _checkedChanges;
	rpl::event_stream<> _openRequests;
	bool _openable = false;
	bool _hasPercent = false;
};

class ItemRow final : public Ui::RippleButton {
public:
	ItemRow(
		QWidget *parent,
		const QString &title,
		const QString &subtitle,
		const QString &sizeText,
		Category category,
		bool checked)
	: RippleButton(parent, st::defaultRippleAnimation)
	, _checkColor([=] { return CategoryColor(category); })
	, _checkStyle(st::localStorageCategoryCheck)
	, _check(_checkStyle, checked, [=] { update(); })
	, _title(this, title, st::localStorageCategoryName)
	, _subtitle(this, subtitle, st::localStorageUsageSubtitle)
	, _size(this, sizeText, st::localStorageCategorySize) {
		_checkStyle.toggledFg = _checkColor.color();
		_title->setAttribute(Qt::WA_TransparentForMouseEvents);
		_subtitle->setAttribute(Qt::WA_TransparentForMouseEvents);
		_size->setAttribute(Qt::WA_TransparentForMouseEvents);
		setClickedCallback([=] {
			const auto value = !_check.checked();
			_check.setChecked(value, anim::type::normal);
			_checkedChanges.fire_copy(value);
		});
	}

	[[nodiscard]] bool checked() const {
		return _check.checked();
	}

	void setChecked(bool checked) {
		_check.setChecked(checked, anim::type::normal);
	}

	rpl::producer<bool> checkedChanges() const {
		return _checkedChanges.events();
	}

protected:
	int resizeGetHeight(int newWidth) override {
		const auto pad = st::localStorageCategoryPadding;
		const auto checkSize = _check.getSize();
		const auto left = pad.left()
			+ checkSize.width()
			+ st::localStorageCategoryCheckSkip;
		const auto right = pad.right();
		const auto top = 8;

		_size->resizeToWidth(std::min(_size->textMaxWidth(), newWidth));
		_size->moveToRight(right, top, newWidth);
		const auto textWidth = std::max(
			_size->x() - st::localStorageCategoryPercentSkip - left,
			60);
		_title->resizeToWidth(textWidth);
		_subtitle->resizeToWidth(textWidth);
		_title->moveToLeft(left, top, newWidth);
		_subtitle->moveToLeft(
			left,
			top + _title->height() + 1,
			newWidth);
		return std::max(
			kCategoryRowHeight,
			top + _title->height() + 1 + _subtitle->height() + 9);
	}

	void paintEvent(QPaintEvent *e) override {
		auto p = QPainter(this);
		paintRipple(p, 0, 0);
		const auto pad = st::localStorageCategoryPadding;
		const auto checkSize = _check.getSize();
		_check.paint(
			p,
			pad.left(),
			9,
			width());
		auto divider = QColor(st::windowBgOver->c);
		divider.setAlpha(140);
		const auto left = pad.left()
			+ checkSize.width()
			+ st::localStorageCategoryCheckSkip;
		p.fillRect(
			QRect(left, height() - 1, width() - left - pad.right(), 1),
			divider);
	}

	QImage prepareRippleMask() const override {
		return Ui::RippleAnimation::RectMask(size());
	}

	QPoint prepareRippleStartPosition() const override {
		return mapFromGlobal(QCursor::pos());
	}

private:
	style::complex_color _checkColor;
	style::Check _checkStyle;
	Ui::RoundCheckView _check;
	object_ptr<Ui::FlatLabel> _title;
	object_ptr<Ui::FlatLabel> _subtitle;
	object_ptr<Ui::FlatLabel> _size;
	rpl::event_stream<bool> _checkedChanges;
};

class BackRow final : public Ui::RippleButton {
public:
	BackRow(QWidget *parent, const QString &title, Fn<void()> callback)
	: RippleButton(parent, st::defaultRippleAnimation)
	, _title(this, title, st::boxTitle) {
		_title->setAttribute(Qt::WA_TransparentForMouseEvents);
		setClickedCallback(std::move(callback));
	}

protected:
	int resizeGetHeight(int newWidth) override {
		return kBackRowHeight;
	}

	void paintEvent(QPaintEvent *e) override {
		auto p = QPainter(this);
		paintRipple(p, 0, 0);
		auto pen = QPen(st::windowSubTextFg->c);
		pen.setWidthF(1.8);
		pen.setCapStyle(Qt::RoundCap);
		pen.setJoinStyle(Qt::RoundJoin);
		p.setPen(pen);
		const auto cy = height() / 2;
		p.drawLine(QPointF(17, cy - 5), QPointF(12, cy));
		p.drawLine(QPointF(12, cy), QPointF(17, cy + 5));
		_title->moveToLeft(32, (height() - _title->height()) / 2, width());
	}

	QImage prepareRippleMask() const override {
		return Ui::RippleAnimation::RectMask(size());
	}

	QPoint prepareRippleStartPosition() const override {
		return mapFromGlobal(QCursor::pos());
	}

private:
	object_ptr<Ui::FlatLabel> _title;
};

class ClearButton final : public Ui::RippleButton {
public:
	explicit ClearButton(QWidget *parent)
	: RippleButton(parent, st::defaultRippleAnimation)
	, _label(st::localStorageClearFont, [=] { update(); }, {
		.splitByWords = true,
		.preserveIndex = true,
		.startFromEnd = true,
		.moveAmplitude = 0.25,
		.duration = crl::time(300),
	})
	, _amount(st::localStorageClearFont, [=] { update(); }, {
		.splitByWords = true,
		.preserveIndex = true,
		.startFromEnd = true,
		.moveAmplitude = 0.25,
		.duration = crl::time(300),
	}) {
	}

	void setText(const QString &label, const QString &amount) {
		_label.setText(label);
		_amount.setText(amount);
		update();
	}

protected:
	int resizeGetHeight(int newWidth) override {
		return 48;
	}

	void paintEvent(QPaintEvent *e) override {
		auto p = QPainter(this);
		auto hq = PainterHighQualityEnabler(p);
		const auto disabled = isDisabled();
		p.setOpacity(disabled ? 0.65 : 1.);

		p.setPen(Qt::NoPen);
		p.setBrush(QColor(kTelegramBlue));
		p.drawRoundedRect(rect(), height() / 2., height() / 2.);
		paintRipple(p, 0, 0);

		const auto font = st::localStorageClearFont;
		const auto labelWidth = _label.currentWidth();
		const auto amountWidth = _amount.currentWidth();
		const auto skip = (amountWidth > 0.) ? 8 : 0;
		const auto left = (width() - labelWidth - skip - amountWidth) / 2.;
		const auto top = (height() - font->height) / 2;
		_label.draw(p, int(std::round(left)), top, QColor(255, 255, 255));
		if (amountWidth > 0.) {
			auto amountColor = QColor(255, 255, 255);
			amountColor.setAlpha(180);
			_amount.draw(
				p,
				int(std::round(left + labelWidth + skip)),
				top,
				amountColor);
		}
	}

	QImage prepareRippleMask() const override {
		return Ui::RippleAnimation::RoundRectMask(size(), height() / 2);
	}

	QPoint prepareRippleStartPosition() const override {
		return mapFromGlobal(QCursor::pos());
	}

private:
	Ui::AnimatedString _label;
	Ui::AnimatedString _amount;
};

[[nodiscard]] not_null<Ui::VerticalLayout*> AddIsland(
		not_null<Ui::VerticalLayout*> parent) {
	const auto island = parent->add(
		object_ptr<Ui::VerticalLayout>(parent),
		st::localStorageIslandMargin);
	island->paintRequest(
	) | rpl::on_next([=] {
		auto p = QPainter(island);
		auto hq = PainterHighQualityEnabler(p);
		const auto radius = st::localStorageIslandRadius;
		p.setPen(Qt::NoPen);
		p.setBrush(st::boxBg);
		p.drawRoundedRect(island->rect(), radius, radius);
	}, island->lifetime());
	return island;
}

void AddAboutLabel(not_null<Ui::VerticalLayout*> parent, QString text) {
	auto label = parent->add(
		object_ptr<Ui::FlatLabel>(
			parent,
			rpl::single(std::move(text)),
			st::localStorageAbout),
		st::localStorageAboutMargin);
	label->setAttribute(Qt::WA_TransparentForMouseEvents);
}

class CleanupSection final : public Settings::Section<CleanupSection> {
public:
	CleanupSection(
		QWidget *parent,
		not_null<Window::SessionController*> controller)
	: Section(parent, controller) {
		setupContent();
	}

	[[nodiscard]] rpl::producer<QString> title() override {
		return rpl::single(Localization::Tr(
			Localization::String::CleanupStorageUsage));
	}

private:
	void setupContent() {
		const auto content = Ui::CreateChild<Ui::VerticalLayout>(this);
		_content = content;
		content->paintRequest(
		) | rpl::on_next([=](QRect clip) {
			QPainter(content).fillRect(clip, st::windowBgOver);
		}, content->lifetime());
		Ui::ResizeFitChild(this, content);
		RescanAndReset();
		ClearingChanges() | rpl::on_next([=](bool clearing) {
			if (clearing) {
				UpdateClearButton();
			} else if (const auto scan = LatestScan()) {
				ApplyScan(*scan);
			}
		}, lifetime());
	}

	void RescanAndReset() {
		auto scan = ScanStorage(!IsClearing());
		if (!IsClearing()) {
			PublishUsage(scan);
		}
		ApplyScan(scan);
	}

	void ApplyScan(const ScanResult &scan) {
		_usage = scan.usage;
		_itemsSelected.assign(_usage.items.size(), true);
		if (_openCategory) {
			const auto index = static_cast<std::size_t>(*_openCategory);
			if (_usage.categories[index].totalBytes == 0) {
				_openCategory.reset();
			}
		}
		Rebuild();
	}

	[[nodiscard]] bool CategoryAllSelected(Category category) const {
		for (auto i = std::size_t(); i != _usage.items.size(); ++i) {
			if (_usage.items[i].category != category) {
				continue;
			}
			if (!_itemsSelected[i]) {
				return false;
			}
		}
		return true;
	}

	void SetCategorySelected(Category category, bool selected) {
		for (auto i = std::size_t(); i != _usage.items.size(); ++i) {
			if (_usage.items[i].category == category) {
				_itemsSelected[i] = selected;
			}
		}
		UpdateSummary();
	}

	[[nodiscard]] std::vector<DonutChart::Slice> BuildSlices() const {
		auto result = std::vector<DonutChart::Slice>();
		for (auto c = std::size_t(); c != Logic::kCategoryCount; ++c) {
			const auto category = static_cast<Category>(c);
			auto selectedBytes = std::uint64_t();
			for (auto i = std::size_t(); i != _usage.items.size(); ++i) {
				const auto &item = _usage.items[i];
				if (item.category == category && _itemsSelected[i]) {
					selectedBytes += item.databaseBytes + item.fileBytes;
				}
			}
			if (selectedBytes > 0) {
				result.push_back(DonutChart::Slice{
					.color = CategoryColor(category),
					.bytes = selectedBytes,
				});
			}
		}
		return result;
	}

	void UpdateSummary() {
		if (_chart) {
			_chart->setSlices(BuildSlices());
		}
		UpdateClearButton();
	}

	void UpdateClearButton() {
		if (!_clearButton) {
			return;
		}
		if (IsClearing()) {
			_clearButton->setText(Localization::Tr(
				Localization::String::CleanupInProgress), QString());
			_clearButton->setDisabled(true);
			return;
		}
		auto selectedBytes = std::uint64_t();
		auto selectedCount = std::uint32_t();
		auto totalCount = std::uint32_t();
		auto allSelected = true;
		for (auto i = std::size_t(); i != _usage.items.size(); ++i) {
			const auto &item = _usage.items[i];
			if (_openCategory && item.category != *_openCategory) {
				continue;
			}
			++totalCount;
			if (_itemsSelected[i]) {
				++selectedCount;
				selectedBytes += item.databaseBytes + item.fileBytes;
			} else {
				allSelected = false;
			}
		}
		if (totalCount == 0) {
			allSelected = false;
		}
		_clearButton->setText(
			allSelected
				? Localization::Tr(Localization::String::CleanupClear)
				: Localization::Tr(
					Localization::String::CleanupClearSelected),
			(selectedBytes > 0) ? FormatBytes(selectedBytes) : QString());
		_clearButton->setDisabled(selectedCount == 0);
	}

	void Rebuild() {
		_content->clear();
		_chart = nullptr;
		_clearButton = nullptr;
		_categoryAllRow = nullptr;
		_itemRows.clear();
		if (_openCategory) {
			BuildCategory();
		} else {
			BuildMain();
		}
	}

	void BuildMain() {
		if (_usage.totalBytes == 0) {
			Ui::AddSkip(_content, 42);
			_content->add(
				object_ptr<CenteredLabel>(
					_content,
					st::normalFont,
					st::windowSubTextFg->c,
					Localization::Tr(
						Localization::String::CleanupEmptyLabel)),
				style::margins(24, 0, 24, 0));
			return;
		}

		_chart = _content->add(object_ptr<DonutChart>(_content));
		_chart->setSlices(BuildSlices());
		_content->add(
			object_ptr<CenteredLabel>(
				_content,
				st::boxTitleFont,
				st::windowBoldFg->c,
				Localization::Tr(
					Localization::String::CleanupStorageUsage)),
			style::margins(16, 0, 16, 0));
		_content->add(
			object_ptr<CenteredLabel>(
				_content,
				st::normalFont,
				st::windowSubTextFg->c,
				Localization::Tr(
					Localization::String::CleanupUsageSummary).arg(
						FormatBytes(_usage.totalBytes))),
			style::margins(24, 3, 24, 0));
		Ui::AddSkip(_content, 8);

		const auto island = AddIsland(_content);
		auto categories = std::vector<Category>();
		for (auto c = 0; c != int(Logic::kCategoryCount); ++c) {
			const auto category = static_cast<Category>(c);
			if (_usage.categories[c].totalBytes > 0) {
				categories.push_back(category);
			}
		}
		std::stable_sort(
			categories.begin(),
			categories.end(),
			[&](Category a, Category b) {
				return _usage.categories[static_cast<std::size_t>(a)]
					.totalBytes > _usage.categories[
						static_cast<std::size_t>(b)].totalBytes;
			});

		for (const auto category : categories) {
			const auto &summary = _usage.categories[
				static_cast<std::size_t>(category)];
			const auto row = island->add(
				object_ptr<CategoryRow>(
					island,
					CategoryTitle(category),
					category,
					CategoryAllSelected(category),
					true));
			row->setPercentText(FormatPercent(
				summary.totalBytes,
				_usage.totalBytes));
			row->setSizeText(FormatBytes(summary.totalBytes));
			row->checkedChanges(
			) | rpl::on_next([=](bool checked) {
				SetCategorySelected(category, checked);
			}, row->lifetime());
			row->openRequests(
			) | rpl::on_next([=] {
				OpenCategory(category);
			}, row->lifetime());
		}

		Ui::AddSkip(island, 4);
		_clearButton = island->add(
			object_ptr<ClearButton>(island),
			st::localStorageClearMargin);
		_clearButton->setClickedCallback([=] {
			ClearCurrentScope();
		});
		Ui::AddSkip(island, st::localStorageIslandPadding);

		AddAboutLabel(
			_content,
			Localization::Tr(Localization::String::CleanupInfo));
		UpdateSummary();
		Ui::AddSkip(_content, st::localStorageBottomSkip);
	}

	void BuildCategory() {
		const auto category = *_openCategory;
		const auto &summary = _usage.categories[
			static_cast<std::size_t>(category)];

		Ui::AddSkip(_content, 8);
		_content->add(
			object_ptr<BackRow>(
				_content,
				CategoryTitle(category),
				[=] {
					_openCategory.reset();
					Rebuild();
				}),
			style::margins(8, 0, 8, 0));
		Ui::AddSkip(_content, 4);

		_chart = _content->add(object_ptr<DonutChart>(_content));
		_chart->setSlices(BuildSlices());
		_content->add(
			object_ptr<CenteredLabel>(
				_content,
				st::normalFont,
				st::windowSubTextFg->c,
				Localization::Tr(
					Localization::String::CleanupUsageSummary).arg(
						FormatBytes(summary.totalBytes))),
			style::margins(24, 2, 24, 0));
		Ui::AddSkip(_content, 8);

		const auto island = AddIsland(_content);
		_categoryAllRow = island->add(
			object_ptr<CategoryRow>(
				island,
				CategoryTitle(category),
				category,
				CategoryAllSelected(category),
				false));
		_categoryAllRow->setPercentText(
			Localization::Tr(Localization::String::CleanupRecordsCount)
				.arg(summary.records));
		_categoryAllRow->setSizeText(FormatBytes(summary.totalBytes));
		_categoryAllRow->checkedChanges(
		) | rpl::on_next([=](bool checked) {
			for (auto i = std::size_t(); i != _usage.items.size(); ++i) {
				if (_usage.items[i].category == category) {
					_itemsSelected[i] = checked;
				}
			}
			for (auto &entry : _itemRows) {
				entry.row->setChecked(checked);
			}
			UpdateSummary();
		}, _categoryAllRow->lifetime());

		auto hasItems = false;
		for (auto i = std::size_t(); i != _usage.items.size(); ++i) {
			const auto &item = _usage.items[i];
			if (item.category != category) {
				continue;
			}
			hasItems = true;
			const auto row = island->add(
				object_ptr<ItemRow>(
					island,
					RecordTitle(item),
					RecordSubtitle(item),
					ItemSizeText(item),
					category,
					_itemsSelected[i]));
			_itemRows.push_back({ i, row });
			row->checkedChanges(
			) | rpl::on_next([=, index = i](bool checked) {
				_itemsSelected[index] = checked;
				if (_categoryAllRow) {
					_categoryAllRow->setChecked(
						CategoryAllSelected(category));
				}
				UpdateSummary();
			}, row->lifetime());
		}

		if (!hasItems) {
			Ui::AddSkip(island, 8);
			island->add(
				object_ptr<CenteredLabel>(
					island,
					st::normalFont,
					st::windowSubTextFg->c,
					Localization::Tr(
						Localization::String::CleanupCategoryEmpty)),
				style::margins(16, 0, 16, 10));
		}

		Ui::AddSkip(island, 4);
		_clearButton = island->add(
			object_ptr<ClearButton>(island),
			st::localStorageClearMargin);
		_clearButton->setClickedCallback([=] {
			ClearCurrentScope();
		});
		Ui::AddSkip(island, st::localStorageIslandPadding);

		AddAboutLabel(
			_content,
			Localization::Tr(Localization::String::CleanupInfo));
		UpdateClearButton();
		Ui::AddSkip(_content, st::localStorageBottomSkip);
	}

	void OpenCategory(Category category) {
		_openCategory = category;
		Rebuild();
	}

	void ClearCurrentScope() {
		if (IsClearing()) {
			return;
		}
		auto mask = std::vector<bool>(_usage.items.size(), false);
		for (auto i = std::size_t(); i != _usage.items.size(); ++i) {
			if (_openCategory && _usage.items[i].category != *_openCategory) {
				continue;
			}
			mask[i] = _itemsSelected[i];
		}
		const auto count = Logic::SelectedCount(_usage, mask);
		if (count == 0) {
			return;
		}
		auto plan = Logic::BuildDeletionPlan(_usage, mask);
		if (plan.removeDeleted.empty()
			&& plan.removeRevisions.empty()
			&& plan.removeFiles.empty()) {
			return;
		}
		ConfirmClear(std::move(plan), count);
	}

	void ConfirmClear(Logic::DeletionPlan plan, std::uint32_t count) {
		const auto weak = base::make_weak(controller());
		const auto beforeBytes = _usage.totalBytes;
		controller()->show(Ui::MakeConfirmBox({
			.text = Localization::Tr(
				Localization::String::CleanupConfirmText)
				.arg(count)
				.arg(FormatBytes(plan.estimatedBytes)),
			.confirmed = [=, plan = std::move(plan)](
					Fn<void()> &&close) mutable {
				// Closing can destroy the confirmation box and its captures.
				const auto controller = weak;
				auto selection = std::move(plan);
				const auto before = beforeBytes;
				close();
				if (!controller.get() || IsClearing()) {
					return;
				}
				(void)StartDeletion(
					[controller]() -> Main::Session* {
						const auto alive = controller.get();
						return alive ? &alive->session() : nullptr;
					},
					std::move(selection),
					before,
					[controller](DeletionResult result) {
						if (const auto alive = controller.get()) {
							alive->showToast(Localization::Tr(
								result.success
									? Localization::String::CleanupDone
									: Localization::String::CleanupIncomplete)
								.arg(FormatBytes(result.freedBytes)));
						}
					});
			},
			.confirmText = Localization::Tr(
				Localization::String::CleanupConfirmAction),
			.cancelText = tr::lng_cancel(tr::now),
			.confirmStyle = &st::attentionBoxButton,
		}));
	}

	struct ItemRowEntry {
		std::size_t index = 0;
		ItemRow *row = nullptr;
	};

	Usage _usage;
	std::vector<bool> _itemsSelected;
	std::optional<Category> _openCategory;
	Ui::VerticalLayout *_content = nullptr;
	DonutChart *_chart = nullptr;
	ClearButton *_clearButton = nullptr;
	CategoryRow *_categoryAllRow = nullptr;
	std::vector<ItemRowEntry> _itemRows;
};

} // namespace

Settings::Type SettingsId() {
	return CleanupSection::Id();
}

const auto kMeta = Settings::Builder::BuildHelper({
	.id = CleanupSection::Id(),
	.parentId = Mod::VibeGram::MessageHistorySectionId(),
	.title = &tr::lng_menu_settings,
	.icon = &st::menuIconStorage,
}, [](Settings::Builder::SectionBuilder &builder) {
});

} // namespace Mod::MessageHistoryCleanup
