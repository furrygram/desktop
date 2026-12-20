/*
This file is part of a custom tdesktop modification.
It is kept outside the official Telegram source tree.
*/
#pragma once

#include "ui/style/style_core_icon.h"
#include "styles/style_basic.h"

namespace Mod::MessageHistory {

[[nodiscard]] const style::icon &EditsHistoryMenuIcon();
[[nodiscard]] const style::IconEmoji &EditedMarkIcon();
[[nodiscard]] const style::IconEmoji &DeletedMarkIcon();

} // namespace Mod::MessageHistory