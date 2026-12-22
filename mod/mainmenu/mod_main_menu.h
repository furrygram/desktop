#pragma once

#include "base/basic_types.h"

namespace Ui {
class VerticalLayout;
}

namespace Settings::Builder {
class SectionBuilder;
}

namespace Mod::MainMenu {

inline constexpr auto kProfile = u"profile";
inline constexpr auto kGroup = u"group";
inline constexpr auto kChannel = u"channel";
inline constexpr auto kContacts = u"contacts";
inline constexpr auto kCalls = u"calls";
inline constexpr auto kSaved = u"saved";
inline constexpr auto kWallet = u"wallet";
inline constexpr auto kNews = u"news";
inline constexpr auto kNight = u"night";
inline constexpr auto kCapture = u"capture";

[[nodiscard]] bool Visible(const char16_t *item);
[[nodiscard]] not_null<Ui::VerticalLayout*> Container(
	not_null<Ui::VerticalLayout*> menu,
	const char16_t *item);
void AddSettings(Settings::Builder::SectionBuilder &builder);

}
