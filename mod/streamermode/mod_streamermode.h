/*
This file is part of a custom tdesktop modification.
It is kept outside the official Telegram source tree.
*/
#pragma once

#include "base/basic_types.h"
#include "rpl/rpl.h"

class QWidget;

namespace Platform {
class Tray;
} // namespace Platform

namespace Ui {
class VerticalLayout;
} // namespace Ui

namespace Settings::Builder {
class SectionBuilder;
} // namespace Settings::Builder

namespace Mod::StreamerMode {

[[nodiscard]] bool Supported();
[[nodiscard]] bool CaptureBlurEnabled();
[[nodiscard]] rpl::producer<bool> CaptureBlurValue();
void SetCaptureBlurEnabled(bool enabled);

void RegisterWindow(QWidget *window);
void UnregisterWindow(QWidget *window);

void AddSettings(Settings::Builder::SectionBuilder &builder);
void AddMainMenuToggle(
	not_null<Ui::VerticalLayout*> menu,
	rpl::producer<QString> title);
void AddTrayToggle(Platform::Tray &tray);

} // namespace Mod::StreamerMode
