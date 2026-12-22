/*
This file is part of a custom tdesktop modification.
It is kept outside the official Telegram source tree.
*/
#pragma once

namespace Settings::Builder {
class SectionBuilder;
} // namespace Settings::Builder

namespace Mod::DeletedSaver {

void AddSettings(::Settings::Builder::SectionBuilder &builder);

} // namespace Mod::DeletedSaver
