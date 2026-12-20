/*
This file is part of a custom tdesktop modification.
It is kept outside the official Telegram source tree.
*/
#include "mod/vibegram/mod_vibegram.h"

#include "mod/lastseen/mod_lastseen.h"
#include "mod/localization/mod_localization.h"
#include "mod/phonespoiler/mod_phone_spoiler.h"
#include "mod/profileid/mod_profile_id.h"
#include "mod/usernamespoiler/mod_username_spoiler.h"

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
#include <QtSvg/QSvgRenderer>

#include <cmath>

namespace Mod::VibeGram {
namespace {

using namespace Settings;
using namespace Settings::Builder;

[[nodiscard]] QString VersionTitle() {
	return u"VibeGram Desktop v"_q + QString::fromLatin1(AppVersionStr);
}

// Render the official vector Telegram logo at the final device-pixel resolution.
[[nodiscard]] QImage RenderTelegramLogo(int pixelSide) {
	if (pixelSide <= 0) {
		return {};
	}
	auto renderer = QSvgRenderer(u":/mod/vibegram/logo.svg"_q);
	if (!renderer.isValid()) {
		return {};
	}
	auto result = QImage(
		pixelSide,
		pixelSide,
		QImage::Format_ARGB32_Premultiplied);
	if (result.isNull()) {
		return result;
	}
	result.fill(Qt::transparent);
	auto p = QPainter(&result);
	p.setRenderHint(QPainter::Antialiasing);
	auto circle = QPainterPath();
	circle.addEllipse(QRectF(0, 0, pixelSide, pixelSide));
	p.setClipPath(circle);
	renderer.render(&p, QRectF(0, 0, pixelSide, pixelSide));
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
			_scaled = RenderTelegramLogo(scaledSide);
			_scaledSide = scaledSide;
		}
		if (_scaled.isNull()) {
			return;
		}
		auto p = QPainter(this);
		p.setRenderHint(QPainter::SmoothPixmapTransform);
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
			rpl::single(Localization::Tr(
				Localization::String::VibeGramDescription)),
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

	builder.addSubsectionTitle(rpl::single(
		Localization::Tr(Localization::String::CategoryNotSorted)));

	builder.addButton({
		.id = u"vibegram/approximate_last_seen"_q,
		.title = rpl::single(Localization::Tr(
			Localization::String::ApproximateLastSeen)),
		.st = &st::settingsButtonNoIcon,
		.toggled = rpl::single(
			Mod::LastSeen::ApproximateLastSeenEnabled()),
		.onClick = [] {
			Mod::LastSeen::SetApproximateLastSeenEnabled(
				!Mod::LastSeen::ApproximateLastSeenEnabled());
		},
		.keywords = {
			u"last seen"_q,
			u"online"_q,
			u"approximate"_q,
			u"vibegram"_q,
		},
	});

	builder.addSkip();
	builder.addSubsectionTitle(rpl::single(
		Localization::Tr(Localization::String::CategoryStreamerMode)));
	Mod::PhoneSpoiler::AddSettings(builder);
	Mod::UsernameSpoiler::AddSettings(builder);
	Mod::ProfileId::AddSettings(builder);
}

void BuildLinks(SectionBuilder &builder) {
	builder.addSkip();
	builder.addDivider();
	builder.addSkip();

	builder.addSubsectionTitle(rpl::single(
		Localization::Tr(Localization::String::Links)));

	const auto controller = builder.controller();
	const auto addPlaceholder = [&](
			rpl::producer<QString> title,
			const style::icon *icon) {
		builder.addButton({
			.title = std::move(title),
			.icon = { icon },
			.label = rpl::single(
				Localization::Tr(Localization::String::Soon)),
			.onClick = [controller] {
				if (controller) {
					controller->showToast(
						Localization::Tr(
							Localization::String::LinksNotConfigured));
				}
			},
		});
	};

	addPlaceholder(
		rpl::single(Localization::Tr(Localization::String::LinkChannel)),
		&st::menuIconChannel);
	addPlaceholder(
		rpl::single(Localization::Tr(Localization::String::LinkChats)),
		&st::menuIconChats);
	addPlaceholder(
		rpl::single(Localization::Tr(Localization::String::LinkTranslate)),
		&st::menuIconTranslate);
	addPlaceholder(
		rpl::single(Localization::Tr(
			Localization::String::LinkDocumentation)),
		&st::menuIconIpAddress);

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

Settings::Type SettingsSectionId() {
	return VibeGramSection::Id();
}

bool IsOwnSettingsSection(const Settings::Type &type) {
	return type == VibeGramSection::Id();
}

void AddSettingsMenuEntry(Settings::Builder::SectionBuilder &builder) {
	builder.addSectionButton({
		.title = rpl::single(Localization::Tr(
			Localization::String::VibeGramSettingsEntry)),
		.targetSection = VibeGramSection::Id(),
		.icon = { &st::menuIconSettings },
		.keywords = { u"vibegram"_q, u"mod"_q, u"modules"_q },
	});
	builder.addSkip();
	builder.addDivider();
	builder.addSkip();
}

} // namespace Mod::VibeGram
