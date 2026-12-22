#pragma once

#include "base/basic_types.h"
#include "rpl/rpl.h"

#include <QtCore/QMap>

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
inline constexpr auto kSettings = u"settings";
inline constexpr auto kBots = u"bots";
inline constexpr auto kNight = u"night";
inline constexpr auto kCapture = u"capture";

class Layout {
public:
	explicit Layout(not_null<Ui::VerticalLayout*> menu);
	[[nodiscard]] not_null<Ui::VerticalLayout*> container(const char16_t *item) const;
	[[nodiscard]] rpl::producer<QString> title(
		const char16_t *item,
		rpl::producer<QString> fallback) const;

private:
	not_null<Ui::VerticalLayout*> _menu;
	QMap<QString, Ui::VerticalLayout*> _containers;
	QMap<QString, QString> _titles;
};

void AddSettings(Settings::Builder::SectionBuilder &builder);

}
