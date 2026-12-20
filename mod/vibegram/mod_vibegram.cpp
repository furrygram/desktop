/*
This file is part of a custom tdesktop modification.
It is kept outside the official Telegram source tree.
*/
#include "mod/vibegram/mod_vibegram.h"

#include "core/version.h"
#include "lang/lang_keys.h"
#include "settings/sections/settings_main.h"
#include "settings/settings_builder.h"
#include "settings/settings_common.h"
#include "settings/settings_common_session.h"
#include "ui/qt_object_factory.h"
#include "ui/rp_widget.h"
#include "ui/widgets/labels.h"
#include "ui/wrap/vertical_layout.h"
#include "window/window_session_controller.h"

#include "styles/style_boxes.h"
#include "styles/style_layers.h"
#include "styles/style_menu_icons.h"
#include "styles/style_settings.h"
#include "ui/style/style_core_scale.h"

#include <QtGui/QImage>
#include <QtGui/QPainter>
#include <QtGui/QPainterPath>

#include <cmath>

namespace Mod::VibeGram {
namespace {

using namespace Settings;
using namespace Settings::Builder;

[[nodiscard]] QString VersionTitle() {
	return u"VibeGram Desktop v"_q + QString::fromLatin1(AppVersionStr);
}

[[nodiscard]] const QImage &TelegramLogoImage() {
	static const auto result = [] {
		auto source = QImage(u":/mod/vibegram/logo.png"_q)
			.convertToFormat(QImage::Format_ARGB32_Premultiplied);
		if (source.isNull()) {
			return source;
		}
		auto left = source.width();
		auto top = source.height();
		auto right = -1;
		auto bottom = -1;
		// Ignore the soft outer glow: the opaque circle bounds are exact.
		for (auto y = 0; y != source.height(); ++y) {
			const auto row = reinterpret_cast<const QRgb*>(
				source.constScanLine(y));
			for (auto x = 0; x != source.width(); ++x) {
				if (qAlpha(row[x]) > 128) {
					left = std::min(left, x);
					top = std::min(top, y);
					right = std::max(right, x);
					bottom = std::max(bottom, y);
				}
			}
		}
		if (right < left || bottom < top) {
			return source;
		}
		const auto centerX = (left + right + 1) / 2;
		const auto centerY = (top + bottom + 1) / 2;
		const auto side = std::max(right - left + 1, bottom - top + 1);
		const auto crop = QRect(
			centerX - side / 2,
			centerY - side / 2,
			side,
			side).intersected(source.rect());
		return source.copy(crop);
	}();
	return result;
}

class TelegramLogo final : public Ui::RpWidget {
public:
	explicit TelegramLogo(QWidget *parent) : Ui::RpWidget(parent) {
		const auto side = st::settingsCloudPasswordIconSize;
		setFixedSize(side, side);
	}

protected:
	void paintEvent(QPaintEvent *) override {
		const auto side = std::min(width(), height());
		if (side <= 0) {
			return;
		}
		const auto ratio = style::DevicePixelRatio();
		const auto padding = std::max(
			1,
			int(std::round(side * 12.0 / 256.0)));
		const auto diameter = std::max(1, side - 2 * padding);
		const auto scaledSide = diameter * ratio;
		if (_scaled.isNull() || _scaledSide != scaledSide) {
			const auto &source = TelegramLogoImage();
			if (source.isNull()) {
				return;
			}
			_scaled = source.scaled(
				scaledSide,
				scaledSide,
				Qt::IgnoreAspectRatio,
				Qt::SmoothTransformation);
			_scaledSide = scaledSide;
		}
		auto p = QPainter(this);
		p.setRenderHint(QPainter::Antialiasing);
		auto circle = QPainterPath();
		circle.addEllipse(QRectF(padding, padding, diameter, diameter));
		p.setClipPath(circle);
		p.drawImage(
			QRectF(padding, padding, diameter, diameter),
			_scaled);
	}

private:
	QImage _scaled;
	int _scaledSide = 0;
};

void BuildLogo(SectionBuilder &builder) {
	builder.add([](const WidgetContext &ctx) -> SectionBuilder::WidgetToAdd {
		auto logo = object_ptr<Ui::RpWidget>(
			object_ptr<TelegramLogo>(ctx.container));
		return {
			.widget = std::move(logo),
			.align = style::al_top,
		};
	});
}

void BuildVersionInfo(SectionBuilder &builder) {
	builder.add([](const WidgetContext &ctx) -> SectionBuilder::WidgetToAdd {
		return {
			.widget = object_ptr<Ui::FlatLabel>(
				ctx.container,
				rpl::single(VersionTitle()),
				st::boxTitle),
			.margin = st::boxRowPadding,
			.align = style::al_top,
		};
	});

	builder.addSkip();

	builder.add([](const WidgetContext &ctx) -> SectionBuilder::WidgetToAdd {
		auto label = object_ptr<Ui::FlatLabel>(
			ctx.container,
			rpl::single(u"Custom Telegram Desktop fork with its own "
				"modules and settings."_q),
			st::settingsSearchNoResults);
		label->setTryMakeSimilarLines(true);
		return {
			.widget = std::move(label),
			.margin = st::boxRowPadding,
			.align = style::al_top,
		};
	});
}

void BuildCategories(SectionBuilder &builder) {
	builder.addSkip();
	builder.addSkip();
	builder.addSkip();
	builder.addSkip();
	builder.addDivider();
	builder.addSkip();

	builder.addSubsectionTitle(rpl::single(u"Categories"_q));

	const auto controller = builder.controller();
	builder.addButton({
		.title = rpl::single(u"No categories yet"_q),
		.icon = { &st::menuIconShowAll },
		.label = rpl::single(u"soon"_q),
		.onClick = [controller] {
			if (controller) {
				controller->showToast(
					u"VibeGram categories will appear here later."_q);
			}
		},
	});
}

void BuildLinks(SectionBuilder &builder) {
	builder.addSkip();
	builder.addDivider();
	builder.addSkip();

	builder.addSubsectionTitle(rpl::single(u"Links"_q));

	const auto controller = builder.controller();
	const auto addPlaceholder = [&](
			rpl::producer<QString> title,
			const style::icon *icon) {
		builder.addButton({
			.title = std::move(title),
			.icon = { icon },
			.label = rpl::single(u"soon"_q),
			.onClick = [controller] {
				if (controller) {
					controller->showToast(
						u"VibeGram links are not configured yet."_q);
				}
			},
		});
	};

	addPlaceholder(rpl::single(u"Channel"_q), &st::menuIconChannel);
	addPlaceholder(rpl::single(u"Chats"_q), &st::menuIconChats);
	addPlaceholder(rpl::single(u"Translate"_q), &st::menuIconTranslate);
	addPlaceholder(rpl::single(u"Documentation"_q), &st::menuIconIpAddress);

	builder.addSkip();
}

class VibeGramSection final : public Section<VibeGramSection> {
public:
	VibeGramSection(
		QWidget *parent,
		not_null<Window::SessionController*> controller);

	[[nodiscard]] rpl::producer<QString> title() override;

private:
	void setupContent();
};

const auto kMeta = BuildHelper({
	.id = VibeGramSection::Id(),
	.parentId = Settings::MainId(),
	.title = &tr::lng_menu_settings, // Search-index title placeholder until we add a localized key.
	.icon = &st::menuIconSettings,
}, [](SectionBuilder &builder) {
	BuildLogo(builder);
	builder.addSkip();
	BuildVersionInfo(builder);
	BuildCategories(builder);
	BuildLinks(builder);
});

rpl::producer<QString> VibeGramSection::title() {
	return rpl::single(QString());
}

VibeGramSection::VibeGramSection(
	QWidget *parent,
	not_null<Window::SessionController*> controller)
: Section(parent, controller) {
	setupContent();
}

void VibeGramSection::setupContent() {
	const auto content = Ui::CreateChild<Ui::VerticalLayout>(this);
	build(content, kMeta.build);
	Ui::ResizeFitChild(this, content);
}

} // namespace

bool IsOwnSettingsSection(const Settings::Type &type) {
	return type == VibeGramSection::Id();
}

void AddSettingsMenuEntry(Settings::Builder::SectionBuilder &builder) {
	builder.addSectionButton({
		.title = rpl::single(u"VibeGram Settings"_q),
		.targetSection = VibeGramSection::Id(),
		.icon = { &st::menuIconSettings },
		.keywords = { u"vibegram"_q, u"mod"_q, u"modules"_q },
	});
	builder.addSkip();
	builder.addDivider();
	builder.addSkip();
}

} // namespace Mod::VibeGram
