/*
This file is part of a custom tdesktop modification.
It is kept outside the official Telegram source tree.
*/
#pragma once

#include <cstdint>
#include <memory>

namespace Ui {
class PopupMenu;
} // namespace Ui

namespace Main {
class Session;
} // namespace Main

namespace ChatHelpers {
class Show;
} // namespace ChatHelpers

namespace Mod::PackOwner {

void AddMenuActions(
	Ui::PopupMenu *menu,
	Main::Session *session,
	std::uint64_t packId,
	std::shared_ptr<ChatHelpers::Show> show);

} // namespace Mod::PackOwner
