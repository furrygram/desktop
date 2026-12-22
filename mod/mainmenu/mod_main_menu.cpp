#include "mod/mainmenu/mod_main_menu.h"

#include "mod/localization/mod_localization.h"
#include "mod/storage/mod_storage_qt.h"
#include "mod/streamermode/mod_streamermode.h"

#include "lang/lang_keys.h"
#include "settings/settings_builder.h"
#include "ui/wrap/slide_wrap.h"
#include "ui/wrap/vertical_layout.h"
#include "styles/style_settings.h"

namespace Mod::MainMenu {
namespace {

QString Key(const char16_t *item) {
	return u"mainmenu.visible."_q + QString::fromUtf16(item);
}

}

bool Visible(const char16_t *item) {
	return Storage::ConfigBool(Key(item), true);
}

not_null<Ui::VerticalLayout*> Container(
		not_null<Ui::VerticalLayout*> menu,
		const char16_t *item) {
	if (!item || Visible(item)) {
		return menu;
	}
	const auto wrap = menu->add(
		object_ptr<Ui::SlideWrap<Ui::VerticalLayout>>(
			menu,
			object_ptr<Ui::VerticalLayout>(menu)));
	wrap->toggle(false, anim::type::instant);
	return wrap->entity();
}

void AddSettings(Settings::Builder::SectionBuilder &builder) {
	builder.addSkip();
	builder.addSubsectionTitle(rpl::single(
		Localization::Tr(Localization::String::MainMenuVisible)));
	const auto add = [&](const char16_t *item, rpl::producer<QString> title) {
		builder.addButton({
			.id = u"vibegram/mainmenu/"_q + QString::fromUtf16(item),
			.title = std::move(title),
			.st = &st::settingsButtonNoIcon,
			.toggled = rpl::single(Visible(item)),
			.onClick = [=] {
				if (!Storage::ConfigSet(Key(item), !Visible(item))) {
					LOG(("Failed to save sidebar visibility."));
				}
			},
		});
	};
	add(kProfile, tr::lng_menu_my_profile());
	add(kGroup, tr::lng_create_group_title());
	add(kChannel, tr::lng_create_channel_title());
	add(kContacts, tr::lng_menu_contacts());
	add(kCalls, tr::lng_menu_calls());
	add(kSaved, tr::lng_saved_messages());
	add(kWallet, tr::lng_wallet_menu());
	add(kNews, tr::lng_menu_news());
	add(kNight, tr::lng_menu_night_mode());
	if (StreamerMode::Supported()) {
		add(kCapture, rpl::single(Localization::Tr(
			Localization::String::MainMenuHideFromStreamTitle)));
	}
	builder.addSkip();
}

}
