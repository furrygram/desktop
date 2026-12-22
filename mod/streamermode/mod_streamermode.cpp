/*
This file is part of a custom tdesktop modification.
It is kept outside the official Telegram source tree.
*/
#include "mod/streamermode/mod_streamermode.h"

#include "mod/brand/mod_brand.h"
#include "mod/localization/mod_localization.h"
#include "mod/storage/mod_storage_qt.h"
#include "platform/platform_tray.h"
#include "settings.h"
#include "settings/settings_builder.h"
#include "settings/settings_common.h"
#include "ui/widgets/buttons.h"
#include "ui/wrap/vertical_layout.h"

#include "styles/style_menu_icons.h"
#include "styles/style_settings.h"
#include "styles/style_window.h"

#include <QtCore/QDir>
#include <QtCore/QFile>
#include <QtCore/QFileInfo>
#include <QtCore/QPointer>
#include <QtCore/QTimer>
#include <QtWidgets/QApplication>
#include <QtWidgets/QWidget>

#ifdef Q_OS_WIN
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>

#ifndef WDA_EXCLUDEFROMCAPTURE
#define WDA_EXCLUDEFROMCAPTURE 0x00000011
#endif
#ifndef WDA_NONE
#define WDA_NONE 0x00000000
#endif
#ifndef WDA_MONITOR
#define WDA_MONITOR 0x00000001
#endif
#endif // Q_OS_WIN

#include <algorithm>
#include <vector>

namespace Mod::StreamerMode {

bool Supported() {
#ifdef Q_OS_WIN
	return true;
#else
	return false;
#endif
}

#ifdef Q_OS_WIN
namespace {

constexpr auto kScanInterval = 250;

constexpr auto kCaptureEnabledKey = "streamermode.capture_enabled";

void MigrateLegacyEnabled() {
	const auto path = cWorkingDir()
		+ u"tdata/vibegram_streamer_capture"_q;
	if (!QFileInfo::exists(path)) {
		return;
	}
	auto ok = true;
	if (!Mod::Storage::ConfigContains(kCaptureEnabledKey)) {
		auto file = QFile(path);
		if (file.open(QIODevice::ReadOnly)) {
			ok = Mod::Storage::ConfigSet(
				kCaptureEnabledKey,
				file.readAll().trimmed() == "1") && ok;
			file.close();
		} else {
			ok = false;
		}
	}
	if (ok) {
		QFile::remove(path);
	}
}

[[nodiscard]] bool LoadEnabled() {
	MigrateLegacyEnabled();
	return Mod::Storage::ConfigBool(kCaptureEnabledKey, false);
}

void SaveEnabled(bool enabled) {
	Mod::Storage::ConfigSet(kCaptureEnabledKey, enabled);
}

struct Entry {
	HWND hwnd = nullptr;
	DWORD previousAffinity = WDA_NONE;
	DWORD appliedAffinity = WDA_NONE;
};

struct State {
	State()
	: enabled(LoadEnabled()) {
	}
	rpl::variable<bool> enabled;
	std::vector<QPointer<QWidget>> windows;
	std::vector<Entry> entries;
	QTimer *timer = nullptr;
	HWINEVENTHOOK hook = nullptr;
};

[[nodiscard]] State &TrackerState() {
	static auto result = new State();
	return *result;
}

[[nodiscard]] bool IsTopLevelWindow(HWND hwnd) {
	if (!hwnd || !IsWindow(hwnd)) {
		return false;
	}
	auto processId = DWORD(0);
	GetWindowThreadProcessId(hwnd, &processId);
	return processId == GetCurrentProcessId()
		&& GetAncestor(hwnd, GA_ROOT) == hwnd;
}

void ApplyWindow(State &state, HWND hwnd) {
	if (!state.enabled.current()
		|| !IsTopLevelWindow(hwnd)
		|| !IsWindowVisible(hwnd)) {
		return;
	}
	const auto tracked = std::find_if(
		state.entries.begin(),
		state.entries.end(),
		[&](const Entry &entry) { return entry.hwnd == hwnd; });
	if (tracked != state.entries.end()) {
		auto current = DWORD(WDA_NONE);
		if (GetWindowDisplayAffinity(hwnd, &current)
			&& current != tracked->appliedAffinity) {
			auto applied = DWORD(WDA_EXCLUDEFROMCAPTURE);
			if (!SetWindowDisplayAffinity(hwnd, applied)) {
				applied = WDA_MONITOR;
				if (!SetWindowDisplayAffinity(hwnd, applied)) {
					return;
				}
			}
			tracked->appliedAffinity = applied;
		}
		return;
	}
	auto previous = DWORD(WDA_NONE);
	if (!GetWindowDisplayAffinity(hwnd, &previous)) {
		previous = WDA_NONE;
	}
	auto applied = DWORD(WDA_EXCLUDEFROMCAPTURE);
	if (!SetWindowDisplayAffinity(hwnd, applied)) {
		applied = WDA_MONITOR;
		if (!SetWindowDisplayAffinity(hwnd, applied)) {
			return;
		}
	}
	state.entries.push_back({ hwnd, previous, applied });
}

void RestoreWindow(const Entry &entry) {
	if (!IsWindow(entry.hwnd)) {
		return;
	}
	auto current = DWORD(WDA_NONE);
	if (GetWindowDisplayAffinity(entry.hwnd, &current)
		&& current == entry.appliedAffinity) {
		SetWindowDisplayAffinity(entry.hwnd, entry.previousAffinity);
	}
}

BOOL CALLBACK EnumWindowsProc(HWND hwnd, LPARAM lParam) {
	ApplyWindow(*reinterpret_cast<State*>(lParam), hwnd);
	return TRUE;
}

void Refresh(State &state) {
	if (!state.enabled.current()) {
		return;
	}
	for (auto i = state.entries.begin(); i != state.entries.end();) {
		if (!IsWindow(i->hwnd)) {
			i = state.entries.erase(i);
		} else if (!IsWindowVisible(i->hwnd)) {
			RestoreWindow(*i);
			i = state.entries.erase(i);
		} else {
			++i;
		}
	}
	EnumWindows(&EnumWindowsProc, reinterpret_cast<LPARAM>(&state));
}

void CALLBACK WinEventProc(
		HWINEVENTHOOK,
		DWORD event,
		HWND hwnd,
		LONG idObject,
		LONG idChild,
		DWORD,
		DWORD) {
	auto &state = TrackerState();
	if (!state.enabled.current()
		|| !hwnd
		|| idObject != OBJID_WINDOW
		|| idChild != CHILDID_SELF) {
		return;
	}
	if (event == EVENT_OBJECT_DESTROY || event == EVENT_OBJECT_HIDE) {
		const auto tracked = std::find_if(
			state.entries.begin(),
			state.entries.end(),
			[&](const Entry &entry) { return entry.hwnd == hwnd; });
		if (tracked != state.entries.end()) {
			if (event == EVENT_OBJECT_HIDE) {
				RestoreWindow(*tracked);
			}
			state.entries.erase(tracked);
		}
		return;
	}
	ApplyWindow(state, hwnd);
}

void EnsureTimer(State &state) {
	if (!state.timer) {
		state.timer = new QTimer(qApp);
		state.timer->setInterval(kScanInterval);
		QObject::connect(
			state.timer,
			&QTimer::timeout,
			qApp,
			[] { Refresh(TrackerState()); });
	}
	if (!state.timer->isActive()) {
		state.timer->start();
	}
}

void StartTracking(State &state) {
	if (!state.enabled.current()) {
		return;
	}
	if (!state.hook) {
		state.hook = SetWinEventHook(
			EVENT_OBJECT_CREATE,
			EVENT_OBJECT_HIDE,
			nullptr,
			&WinEventProc,
			GetCurrentProcessId(),
			0,
			WINEVENT_OUTOFCONTEXT);
	}
	EnsureTimer(state);
	Refresh(state);
}

void StopTracking(State &state) {
	if (state.hook) {
		UnhookWinEvent(state.hook);
		state.hook = nullptr;
	}
	if (state.timer) {
		state.timer->stop();
	}
	for (const auto &entry : state.entries) {
		RestoreWindow(entry);
	}
	state.entries.clear();
}

void ApplyEnabledState(bool enabled) {
	auto &state = TrackerState();
	if (enabled) {
		StartTracking(state);
	} else {
		StopTracking(state);
	}
}

} // namespace
#endif // Q_OS_WIN

bool CaptureBlurEnabled() {
#ifdef Q_OS_WIN
	return TrackerState().enabled.current();
#else
	return false;
#endif
}

rpl::producer<bool> CaptureBlurValue() {
#ifdef Q_OS_WIN
	return TrackerState().enabled.value();
#else
	return rpl::single(false);
#endif
}

void SetCaptureBlurEnabled(bool enabled) {
#ifdef Q_OS_WIN
	auto &state = TrackerState();
	if (state.enabled.current() == enabled) {
		return;
	}
	state.enabled = enabled;
	SaveEnabled(enabled);
	ApplyEnabledState(enabled);
#else
	(void)enabled;
#endif
}

void AddMainMenuToggle(
		not_null<Ui::VerticalLayout*> menu,
		rpl::producer<QString> title) {
	if (!Supported()) {
		return;
	}
	const auto button = Settings::AddButtonWithIcon(
		menu,
		std::move(title),
		st::mainMenuButton,
		{ &st::menuIconStealth });
	button->toggleOn(CaptureBlurValue());
	button->toggledChanges(
	) | rpl::on_next([=](bool enabled) {
		SetCaptureBlurEnabled(enabled);
	}, button->lifetime());
}

void AddTrayToggle(Platform::Tray &tray) {
	if (!Supported()) {
		return;
	}
	tray.addAction(
		CaptureBlurValue() | rpl::map([](bool enabled) {
			return Localization::Tr(enabled
				? Localization::String::TrayCaptureGuardDisable
				: Localization::String::TrayCaptureGuardEnable);
		}),
		[] {
			SetCaptureBlurEnabled(!CaptureBlurEnabled());
		});
}

void RegisterWindow(QWidget *window) {
#ifdef Q_OS_WIN
	if (!window) {
		return;
	}
	auto &state = TrackerState();
	const auto already = std::any_of(
		state.windows.begin(),
		state.windows.end(),
		[&](const QPointer<QWidget> &entry) {
			return entry.data() == window;
		});
	if (!already) {
		state.windows.emplace_back(window);
	}
	if (state.enabled.current()) {
		StartTracking(state);
	}
#else
	(void)window;
#endif
}

void UnregisterWindow(QWidget *window) {
#ifdef Q_OS_WIN
	auto &state = TrackerState();
	state.windows.erase(
		std::remove_if(
			state.windows.begin(),
			state.windows.end(),
			[&](const QPointer<QWidget> &entry) {
				return !entry || entry.data() == window;
			}),
		state.windows.end());
	if (state.windows.empty() && state.enabled.current()) {
		StopTracking(state);
	}
#else
	(void)window;
#endif
}

void AddSettings(Settings::Builder::SectionBuilder &builder) {
	if (!Supported()) {
		return;
	}
	builder.addButton({
		.id = u"vibegram/streamer_capture_blur"_q,
		.title = rpl::single(Localization::Tr(
			Localization::String::StreamerCaptureTitle)),
		.st = &st::settingsButtonNoIcon,
		.toggled = rpl::single(CaptureBlurEnabled()),
		.onClick = [] {
			SetCaptureBlurEnabled(!CaptureBlurEnabled());
		},
		.keywords = {
			u"streamer"_q,
			u"stream"_q,
			u"discord"_q,
			u"twitch"_q,
			u"obs"_q,
			u"capture"_q,
			u"hide"_q,
			u"screen"_q,
			u"vibegram"_q,
			u"стрим"_q,
			u"скрыть"_q,
		},
	});
	builder.addDividerText(rpl::single(Localization::Tr(
		Localization::String::StreamerCaptureAbout)
			.arg(Mod::Brand::Name())));
	builder.addSkip();
}

} // namespace Mod::StreamerMode
