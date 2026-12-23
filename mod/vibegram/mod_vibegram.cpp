/*
This file is part of a custom tdesktop modification.
It is kept outside the official Telegram source tree.
*/
#include "mod/vibegram/mod_vibegram.h"

#include "mod/ads/mod_ads.h"
#include "mod/linkcleaner/mod_link_cleaner.h"
#include "mod/stablechats/mod_stable_chats.h"
#include "mod/auth/mod_auth.h"
#include "mod/brand/mod_brand.h"
#include "mod/lastseen/mod_lastseen.h"
#include "mod/localization/mod_localization.h"
#include "mod/mainmenu/mod_main_menu.h"
#include "mod/msghistory/mod_msg_history.h"
#include "mod/msghistorycleanup/mod_history_cleanup.h"
#include "mod/streamermode/phonespoiler/mod_phone_spoiler.h"
#include "mod/profileid/mod_profile_id.h"
#include "mod/streamermode/mod_streamermode.h"
#include "mod/streamermode/usernamespoiler/mod_username_spoiler.h"

#include "core/version.h"
#include "lang/lang_keys.h"
#include "settings/sections/settings_main.h"
#include "settings/settings_builder.h"
#include "settings/settings_common.h"
#include "settings/settings_common_session.h"
#include "ui/qt_object_factory.h"
#include "ui/rp_widget.h"
#include "ui/round_rect.h"
#include "ui/widgets/buttons.h"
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
	return Mod::Brand::DesktopName()
		+ u" v"_q
		+ QString::fromLatin1(AppVersionStr);
}

[[nodiscard]] QImage RenderBrandLogo(int pixelSide) {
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
	renderer.render(&p, QRectF(0, 0, pixelSide, pixelSide));
	return result;
}

class BrandLogo final : public Ui::RpWidget {
public:
	explicit BrandLogo(QWidget *parent) : Ui::RpWidget(parent) {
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
		const auto scaledSide = int(std::round(side * ratio));
		if (_scaled.isNull() || _scaledSide != scaledSide) {
			_scaled = RenderBrandLogo(scaledSide);
			_scaledSide = scaledSide;
		}
		if (_scaled.isNull()) {
			return;
		}
		auto p = QPainter(this);
		p.setRenderHint(QPainter::SmoothPixmapTransform);
		p.drawImage(QRectF(0, 0, side, side), _scaled);
	}

private:
	QImage _scaled;
	int _scaledSide = 0;
};

void BuildLogo(SectionBuilder &builder) {
	builder.add([](const WidgetContext &ctx) -> SectionBuilder::WidgetToAdd {
		auto logo = object_ptr<Ui::RpWidget>(
			object_ptr<BrandLogo>(ctx.container));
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

[[nodiscard]] Settings::Type NotSortedSettingsId();
[[nodiscard]] Settings::Type StreamerModeSettingsId();
[[nodiscard]] Settings::Type MessageHistorySettingsId();
[[nodiscard]] Settings::Type MainMenuSettingsId();

void BuildAuthStatus(SectionBuilder &builder) {
	const auto controller = builder.controller();
	builder.add([controller](const WidgetContext &ctx) -> SectionBuilder::WidgetToAdd {
		const auto session = controller ? &controller->session() : nullptr;
		auto text = Mod::Auth::StatusTextValue(session)
			| rpl::map([](QString status) {
				return Localization::Tr(
					Localization::String::AuthStatusTitle)
					+ u": "
					+ std::move(status);
			});
		auto label = object_ptr<Ui::FlatLabel>(
			ctx.container,
			std::move(text),
			st::settingsSearchNoResults);
		label->setTryMakeSimilarLines(true);
		return {
			.widget = std::move(label),
			.margin = st::boxRowPadding,
			.align = style::al_top,
		};
	});
}

void BuildApproximateLastSeen(SectionBuilder &builder) {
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
			u"онлайн"_q,
		},
	});
}

void BuildHideAds(SectionBuilder &builder) {
	builder.addButton({
		.id = u"vibegram/hide_ads"_q,
		.title = rpl::single(Localization::Tr(
			Localization::String::HideAds)),
		.st = &st::settingsButtonNoIcon,
		.toggled = rpl::single(Mod::Ads::Hidden()),
		.onClick = [] {
			Mod::Ads::SetHidden(!Mod::Ads::Hidden());
		},
		.keywords = {
			u"ads"_q,
			u"sponsored"_q,
			u"promo"_q,
			u"vibegram"_q,
		},
	});
}

void BuildNotSortedContent(SectionBuilder &builder) {
	builder.addSkip();
	BuildApproximateLastSeen(builder);
	Mod::ProfileId::AddDisplaySettings(builder);
	BuildHideAds(builder);
	builder.addButton({
		.id = u"vibegram/stable_chat_list"_q,
		.title = rpl::single(Localization::Tr(Localization::String::StableChatList)),
		.st = &st::settingsButtonNoIcon,
		.toggled = rpl::single(Mod::StableChats::Enabled()),
		.onClick = [] {
			Mod::StableChats::SetEnabled(!Mod::StableChats::Enabled());
		},
		.keywords = { u"stable"_q, u"chat list"_q, u"freeze"_q, u"сортировка"_q },
	});
	builder.addButton({
		.id = u"vibegram/clean_tracking_links"_q,
		.title = rpl::single(Localization::Tr(Localization::String::CleanTrackingLinks)),
		.st = &st::settingsButtonNoIcon,
		.toggled = rpl::single(Mod::LinkCleaner::Enabled()),
		.onClick = [] {
			Mod::LinkCleaner::SetEnabled(!Mod::LinkCleaner::Enabled());
		},
		.keywords = { u"tracking"_q, u"utm"_q, u"links"_q, u"ссылки"_q },
	});
	// A reactive setting already drives the switch. Ignore the built-in
	// click toggle, which would otherwise invert the new value once more.
	if (const auto button = builder.addButton({
		.id = u"vibegram/paste_link_on_selection"_q,
		.title = rpl::single(Localization::Tr(Localization::String::PasteLinkOnSelection)),
		.st = &st::settingsButtonNoIcon,
		.keywords = { u"paste"_q, u"link"_q, u"hyperlink"_q, u"ctrl+v"_q },
	})) {
		button->toggleOn(Mod::LinkCleaner::PasteLinkEnabledValue(), true);
		button->setClickedCallback([] {
			Mod::LinkCleaner::SetPasteLinkEnabled(!Mod::LinkCleaner::PasteLinkEnabled());
		});
	}
	if (const auto button = builder.addButton({
		.id = u"vibegram/paste_link_without_preview"_q,
		.title = rpl::single(Localization::Tr(Localization::String::PasteLinkDisablePreview)),
		.st = &st::settingsButton,
		.keywords = { u"preview"_q, u"embed"_q, u"link"_q },
		.shown = Mod::LinkCleaner::PasteLinkEnabledValue(),
	})) {
		button->toggleOn(Mod::LinkCleaner::DisablePreviewValue(), true);
		button->setClickedCallback([] {
			Mod::LinkCleaner::SetDisablePreview(!Mod::LinkCleaner::DisablePreview());
		});
	}
	builder.addSkip();
}

void BuildStreamerModeContent(SectionBuilder &builder) {
	builder.addSkip();
	Mod::StreamerMode::AddSettings(builder);
	builder.addSubsectionTitle(rpl::single(
		Localization::Tr(Localization::String::MaskingTitle)));
	Mod::PhoneSpoiler::AddSettings(builder);
	Mod::UsernameSpoiler::AddSettings(builder);
	Mod::ProfileId::AddMaskingSettings(builder);
	builder.addSkip();
}

void BuildMessageHistoryContent(SectionBuilder &builder) {
	Mod::MessageHistoryCleanup::AddSettings(builder);
	Mod::MessageHistory::AddSettings(builder);
}

void BuildCategories(SectionBuilder &builder) {
	builder.addSkip();
	builder.addSkip();
	builder.addSkip();
	builder.addSkip();
	builder.addDivider();
	builder.addSkip();

	builder.addSubsectionTitle(rpl::single(
		Localization::Tr(Localization::String::Categories)));

	builder.addSectionButton({
		.title = rpl::single(Localization::Tr(
			Localization::String::CategoryNotSorted)),
		.targetSection = NotSortedSettingsId(),
		.icon = { &st::menuIconStar },
		.keywords = {
			u"not sorted"_q,
			u"misc"_q,
			u"vibegram"_q,
			u"без сортировки"_q,
		},
	});
	builder.addSectionButton({
		.title = rpl::single(Localization::Tr(
			Localization::String::CategoryStreamerMode)),
		.targetSection = StreamerModeSettingsId(),
		.icon = { &st::menuIconUserHide },
		.keywords = {
			u"streamer"_q,
			u"mask"_q,
			u"spoiler"_q,
			u"hide"_q,
			u"режим стримера"_q,
			u"маскировка"_q,
		},
	});
	builder.addSectionButton({
		.title = rpl::single(Localization::Tr(
			Localization::String::CategoryMessageHistory)),
		.targetSection = MessageHistorySettingsId(),
		.icon = { &st::menuIconArchive },
		.keywords = {
			u"message history"_q,
			u"deleted"_q,
			u"edited"_q,
			u"history"_q,
			u"vibegram"_q,
		},
	});
	builder.addSectionButton({
		.title = rpl::single(Localization::Tr(
			Localization::String::CategoryMainMenu)),
		.targetSection = MainMenuSettingsId(),
		.icon = { &st::menuIconChats },
		.keywords = { u"sidebar"_q, u"боковое меню"_q },
	});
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
	BuildAuthStatus(builder);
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

class NotSortedSection final : public Section<NotSortedSection> {
public:
	NotSortedSection(
		QWidget *parent,
		not_null<Window::SessionController*> controller);

	[[nodiscard]] rpl::producer<QString> title() override;

private:
	void setupContent();
};

class StreamerModeSection final : public Section<StreamerModeSection> {
public:
	StreamerModeSection(
		QWidget *parent,
		not_null<Window::SessionController*> controller);

	[[nodiscard]] rpl::producer<QString> title() override;

private:
	void setupContent();
};

class MessageHistorySection final : public Section<MessageHistorySection> {
public:
	MessageHistorySection(
		QWidget *parent,
		not_null<Window::SessionController*> controller);

	[[nodiscard]] rpl::producer<QString> title() override;

private:
	void setupContent();
};

class MainMenuSection final : public Section<MainMenuSection> {
public:
	MainMenuSection(
		QWidget *parent,
		not_null<Window::SessionController*> controller);

	[[nodiscard]] rpl::producer<QString> title() override;

	const Ui::RoundRect *bottomSkipRounding() const override {
		return &_bottomSkipRounding;
	}

private:
	void setupContent();

	const Ui::RoundRect _bottomSkipRounding{ st::boxRadius, st::boxDividerBg };
};

const auto kNotSortedMeta = BuildHelper({
	.id = NotSortedSection::Id(),
	.parentId = VibeGramSection::Id(),
	.title = &tr::lng_menu_settings,
	.icon = &st::menuIconStar,
}, [](SectionBuilder &builder) {
	BuildNotSortedContent(builder);
});

const auto kStreamerModeMeta = BuildHelper({
	.id = StreamerModeSection::Id(),
	.parentId = VibeGramSection::Id(),
	.title = &tr::lng_menu_settings,
	.icon = &st::menuIconUserHide,
}, [](SectionBuilder &builder) {
	BuildStreamerModeContent(builder);
});

const auto kMessageHistoryMeta = BuildHelper({
	.id = MessageHistorySection::Id(),
	.parentId = VibeGramSection::Id(),
	.title = &tr::lng_menu_settings,
	.icon = &st::menuIconArchive,
}, [](SectionBuilder &builder) {
	BuildMessageHistoryContent(builder);
});

const auto kMainMenuMeta = BuildHelper({
	.id = MainMenuSection::Id(),
	.parentId = VibeGramSection::Id(),
	.title = &tr::lng_menu_settings,
	.icon = &st::menuIconChats,
}, [](SectionBuilder &builder) {
	Mod::MainMenu::AddSettings(builder);
});

NotSortedSection::NotSortedSection(
	QWidget *parent,
	not_null<Window::SessionController*> controller)
: Section(parent, controller) {
	setupContent();
}

rpl::producer<QString> NotSortedSection::title() {
	return rpl::single(
		Localization::Tr(Localization::String::CategoryNotSorted));
}

void NotSortedSection::setupContent() {
	const auto content = Ui::CreateChild<Ui::VerticalLayout>(this);
	build(content, kNotSortedMeta.build);
	Ui::ResizeFitChild(this, content);
}

StreamerModeSection::StreamerModeSection(
	QWidget *parent,
	not_null<Window::SessionController*> controller)
: Section(parent, controller) {
	setupContent();
}

rpl::producer<QString> StreamerModeSection::title() {
	return rpl::single(
		Localization::Tr(Localization::String::CategoryStreamerMode));
}

void StreamerModeSection::setupContent() {
	const auto content = Ui::CreateChild<Ui::VerticalLayout>(this);
	build(content, kStreamerModeMeta.build);
	Ui::ResizeFitChild(this, content);
}

MessageHistorySection::MessageHistorySection(
	QWidget *parent,
	not_null<Window::SessionController*> controller)
: Section(parent, controller) {
	setupContent();
}

rpl::producer<QString> MessageHistorySection::title() {
	return rpl::single(
		Localization::Tr(Localization::String::CategoryMessageHistory));
}

void MessageHistorySection::setupContent() {
	const auto content = Ui::CreateChild<Ui::VerticalLayout>(this);
	build(content, kMessageHistoryMeta.build);
	Ui::ResizeFitChild(this, content);
}

MainMenuSection::MainMenuSection(
	QWidget *parent,
	not_null<Window::SessionController*> controller)
: Section(parent, controller) {
	setupContent();
}

rpl::producer<QString> MainMenuSection::title() {
	return rpl::single(
		Localization::Tr(Localization::String::CategoryMainMenu));
}

void MainMenuSection::setupContent() {
	const auto content = Ui::CreateChild<Ui::VerticalLayout>(this);
	build(content, kMainMenuMeta.build);
	Ui::ResizeFitChild(this, content);
}

Settings::Type NotSortedSettingsId() {
	return NotSortedSection::Id();
}

Settings::Type StreamerModeSettingsId() {
	return StreamerModeSection::Id();
}

Settings::Type MessageHistorySettingsId() {
	return MessageHistorySection::Id();
}

Settings::Type MainMenuSettingsId() {
	return MainMenuSection::Id();
}

} // namespace

const QImage &WindowLogo() {
	static const auto result = RenderBrandLogo(512);
	return result;
}

Settings::Type SettingsSectionId() {
	return VibeGramSection::Id();
}

Settings::Type NotSortedSectionId() {
	return NotSortedSettingsId();
}

Settings::Type MessageHistorySectionId() {
	return MessageHistorySettingsId();
}

bool IsOwnSettingsSection(const Settings::Type &type) {
	return type == VibeGramSection::Id();
}

void AddSettingsMenuEntry(Settings::Builder::SectionBuilder &builder) {
	builder.addSectionButton({
		.title = rpl::single(Localization::Tr(
			Localization::String::VibeGramSettingsEntry)
				.arg(Mod::Brand::Name())),
		.targetSection = VibeGramSection::Id(),
		.icon = { &st::menuIconSettings },
		.keywords = { u"mod"_q, u"modules"_q },
	});
	builder.addSkip();
	builder.addDivider();
	builder.addSkip();
}

} // namespace Mod::VibeGram
