/*
This file is part of a custom tdesktop modification.
It is kept outside the official Telegram source tree.
*/
#pragma once

#include "settings/settings_type.h"

namespace Settings::Builder {
class SectionBuilder;
} // namespace Settings::Builder

namespace Mod::VibeGram {

void AddSettingsMenuEntry(Settings::Builder::SectionBuilder &builder);

[[nodiscard]] Settings::Type SettingsSectionId();
[[nodiscard]] Settings::Type NotSortedSectionId();
[[nodiscard]] Settings::Type MessageHistorySectionId();
[[nodiscard]] bool IsOwnSettingsSection(const Settings::Type &type);

} // namespace Mod::VibeGram
