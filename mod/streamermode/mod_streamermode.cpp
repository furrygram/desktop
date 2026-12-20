/*
This file is part of a custom tdesktop modification.
It is kept outside the official Telegram source tree.
*/
#include "mod/streamermode/mod_streamermode.h"

#include "base/event_filter.h"
#include "mod/localization/mod_localization.h"
#include "settings.h"
#include "settings/settings_builder.h"
#include "settings/settings_common.h"
#include "ui/widgets/buttons.h"
#include "ui/widgets/rp_window.h"
#include "ui/wrap/vertical_layout.h"

#include "styles/style_menu_icons.h"
#include "styles/style_settings.h"
#include "styles/style_widgets.h"
#include "styles/style_window.h"

#include <QtCore/QAbstractNativeEventFilter>
#include <QtCore/QByteArray>
#include <QtCore/QDir>
#include <QtCore/QFile>
#include <QtCore/QPointer>
#include <QtCore/QTimer>
#include <QtGui/QPainter>
#include <QtGui/QPainterPath>
#include <QtGui/QRegion>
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
#include <memory>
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

constexpr auto kTickInterval = 200;

[[nodiscard]] QString SettingsPath() {
	return cWorkingDir() + u"tdata/vibegram_streamer_capture"_q;
}

[[nodiscard]] bool LoadEnabled() {
	auto file = QFile(SettingsPath());
	if (!file.open(QIODevice::ReadOnly)) {
		return false;
	}
	return file.readAll().trimmed() == "1";
}

void SaveEnabled(bool enabled) {
	QDir().mkpath(cWorkingDir() + u"tdata"_q);
	auto file = QFile(SettingsPath());
	if (file.open(QIODevice::WriteOnly | QIODevice::Truncate)) {
		file.write(enabled ? "1" : "0");
	}
}

class BlurBackdrop final : public QWidget {
public:
	BlurBackdrop()
	: QWidget(
		nullptr,
		Qt::Tool
			| Qt::FramelessWindowHint
			| Qt::WindowTransparentForInput
			| Qt::WindowDoesNotAcceptFocus
			| Qt::NoDropShadowWindowHint) {
		setAttribute(Qt::WA_ShowWithoutActivating);
		setAttribute(Qt::WA_TransparentForMouseEvents);
		setAttribute(Qt::WA_QuitOnClose, false);
		setFocusPolicy(Qt::NoFocus);
	}

	void setCornerRadius(int radius) {
		if (_radius == radius) {
			return;
		}
		_radius = radius;
		updateMask();
	}

protected:
	void resizeEvent(QResizeEvent *e) override {
		QWidget::resizeEvent(e);
		updateMask();
	}

	void paintEvent(QPaintEvent *) override {
		auto p = QPainter(this);
		p.fillRect(rect(), Qt::black);
	}

private:
	void updateMask() {
		if (_radius <= 0) {
			clearMask();
			return;
		}
		auto path = QPainterPath();
		path.addRoundedRect(QRectF(rect()), _radius, _radius);
		setMask(QRegion(path.toFillPolygon().toPolygon()));
	}

	int _radius = 0;
};

struct FrameInsets {
	int left = 0;
	int top = 0;
	int right = 0;
	int bottom = 0;
	bool valid = false;
};

struct Tracker {
	QPointer<QWidget> window;
	HWND hwnd = nullptr;
	DWORD previousAffinity = WDA_NONE;
	bool protectedWindow = false;
	std::unique_ptr<BlurBackdrop> backdrop;
	rpl::lifetime filterLifetime;
	FrameInsets insets;
	bool inSizeMove = false;
	bool positioning = false;
};

class NativeFilter final : public QAbstractNativeEventFilter {
public:
	bool nativeEventFilter(
		const QByteArray &eventType,
		void *message,
		qintptr *) override;
};

struct State {
	State()
	: enabled(LoadEnabled()) {
	}
	rpl::variable<bool> enabled;
	std::vector<QPointer<QWidget>> windows;
	std::vector<std::unique_ptr<Tracker>> trackers;
	QTimer *timer = nullptr;
	std::unique_ptr<NativeFilter> nativeFilter;
};

[[nodiscard]] State &TrackerState() {
	static auto result = new State();
	return *result;
}

void EnsureNativeFilter(State &state) {
	if (!state.nativeFilter) {
		state.nativeFilter = std::make_unique<NativeFilter>();
		qApp->installNativeEventFilter(state.nativeFilter.get());
	}
}

void RemoveNativeFilter(State &state) {
	if (state.nativeFilter) {
		qApp->removeNativeEventFilter(state.nativeFilter.get());
		state.nativeFilter.reset();
	}
}

void RestoreProtection(Tracker &tracker) {
	if (tracker.hwnd && tracker.protectedWindow) {
		auto current = DWORD(WDA_NONE);
		if (GetWindowDisplayAffinity(tracker.hwnd, &current)
			&& (current == WDA_EXCLUDEFROMCAPTURE
				|| current == WDA_MONITOR)) {
			SetWindowDisplayAffinity(tracker.hwnd, tracker.previousAffinity);
		}
	}
	tracker.protectedWindow = false;
	tracker.hwnd = nullptr;
}

void EnsureProtection(Tracker &tracker, QWidget *window) {
	const auto hwnd = reinterpret_cast<HWND>(window->winId());
	if (!hwnd) {
		return;
	}
	if (tracker.hwnd == hwnd && tracker.protectedWindow) {
		return;
	}
	RestoreProtection(tracker);
	auto affinity = DWORD(WDA_NONE);
	if (!GetWindowDisplayAffinity(hwnd, &affinity)) {
		affinity = WDA_NONE;
	}
	tracker.hwnd = hwnd;
	tracker.previousAffinity = affinity;
	if (!SetWindowDisplayAffinity(hwnd, WDA_EXCLUDEFROMCAPTURE)) {
		SetWindowDisplayAffinity(hwnd, WDA_MONITOR);
	}
	tracker.protectedWindow = true;
}

[[nodiscard]] QRect VisibleFrame(QWidget *window) {
	if (const auto rp = dynamic_cast<Ui::RpWindow*>(window)) {
		auto result = QRect();
		if (const auto title = rp->titleWidget();
			title && title->isVisible()) {
			result |= QRect(
				title->mapTo(window, QPoint(0, 0)),
				title->size());
		}
		const auto body = rp->body().get();
		if (body && body->isVisible()) {
			result |= QRect(
				body->mapTo(window, QPoint(0, 0)),
				body->size());
		}
		if (!result.isEmpty()) {
			return result.intersected(window->rect());
		}
	}
	return window->rect();
}

void HideBackdrop(Tracker &tracker) {
	if (tracker.backdrop && tracker.backdrop->isVisible()) {
		tracker.backdrop->hide();
	}
}

[[nodiscard]] HWND BackdropHandle(const Tracker &tracker) {
	return tracker.backdrop
		? reinterpret_cast<HWND>(tracker.backdrop->winId())
		: nullptr;
}

void ApplyBackdropRect(
		Tracker &tracker,
		HWND windowHandle,
		HWND backdropHandle,
		const RECT &windowRect) {
	if (!tracker.insets.valid) {
		return;
	}
	const auto width = (windowRect.right - windowRect.left)
		- tracker.insets.left
		- tracker.insets.right;
	const auto height = (windowRect.bottom - windowRect.top)
		- tracker.insets.top
		- tracker.insets.bottom;
	if (width <= 0 || height <= 0) {
		return;
	}
	const auto x = windowRect.left + tracker.insets.left;
	const auto y = windowRect.top + tracker.insets.top;
	auto current = RECT();
	if (GetWindowRect(backdropHandle, &current)
		&& current.left == x
		&& current.top == y
		&& current.right == x + width
		&& current.bottom == y + height) {
		return;
	}
	tracker.positioning = true;
	SetWindowPos(
		backdropHandle,
		windowHandle,
		x,
		y,
		width,
		height,
		SWP_NOACTIVATE | SWP_NOOWNERZORDER);
	tracker.positioning = false;
}

void SyncNativeBackdropGeometry(Tracker &tracker) {
	if (tracker.positioning || !tracker.hwnd || !tracker.insets.valid) {
		return;
	}
	const auto backdropHandle = BackdropHandle(tracker);
	if (!backdropHandle) {
		return;
	}
	auto windowRect = RECT();
	if (!GetWindowRect(tracker.hwnd, &windowRect)) {
		return;
	}
	ApplyBackdropRect(
		tracker,
		tracker.hwnd,
		backdropHandle,
		windowRect);
}

void HandleNativeMessage(const MSG &msg) {
	auto &state = TrackerState();
	if (!state.enabled.current() || !msg.hwnd) {
		return;
	}
	for (auto &tracker : state.trackers) {
		if (!tracker || tracker->hwnd != msg.hwnd) {
			continue;
		}
		if (msg.message == WM_ENTERSIZEMOVE) {
			tracker->inSizeMove = true;
			return;
		} else if (msg.message == WM_EXITSIZEMOVE) {
			tracker->inSizeMove = false;
			return;
		}
		if (tracker->positioning
			|| !tracker->backdrop
			|| !tracker->insets.valid
			|| IsIconic(msg.hwnd)) {
			return;
		}
		const auto backdropHandle = BackdropHandle(*tracker);
		if (!backdropHandle) {
			return;
		}
		if (msg.message == WM_WINDOWPOSCHANGING
			|| msg.message == WM_WINDOWPOSCHANGED) {
			const auto pos = reinterpret_cast<const WINDOWPOS*>(msg.lParam);
			if (!pos) {
				return;
			}
			auto rect = RECT();
			if (!GetWindowRect(msg.hwnd, &rect)) {
				return;
			}
			auto width = rect.right - rect.left;
			auto height = rect.bottom - rect.top;
			if (!(pos->flags & SWP_NOSIZE)) {
				width = pos->cx;
				height = pos->cy;
			}
			if (!(pos->flags & SWP_NOMOVE)) {
				rect.left = pos->x;
				rect.top = pos->y;
			}
			rect.right = rect.left + width;
			rect.bottom = rect.top + height;
			ApplyBackdropRect(
				*tracker,
				msg.hwnd,
				backdropHandle,
				rect);
		} else if (msg.message == WM_MOVE || msg.message == WM_SIZE) {
			SyncNativeBackdropGeometry(*tracker);
		}
		return;
	}
}

bool NativeFilter::nativeEventFilter(
		const QByteArray &eventType,
		void *message,
		qintptr *) {
	if (eventType == "windows_generic_MSG") {
		const auto msg = static_cast<const MSG*>(message);
		if (msg) {
			HandleNativeMessage(*msg);
		}
	}
	return false;
}

void SyncBackdropGeometry(Tracker &tracker, QWidget *window) {
	EnsureProtection(tracker, window);
	if (!tracker.backdrop) {
		tracker.backdrop = std::make_unique<BlurBackdrop>();
	}
	const auto frame = VisibleFrame(window);
	if (frame.isEmpty()) {
		return;
	}
	const auto geometry = QRect(
		window->mapToGlobal(frame.topLeft()),
		frame.size());
	tracker.backdrop->setCornerRadius(
		(window->isMaximized() || window->isFullScreen())
			? 0
			: st::callRadius);
	if (tracker.backdrop->geometry() != geometry) {
		tracker.backdrop->setGeometry(geometry);
	}
	if (!tracker.backdrop->isVisible()) {
		tracker.backdrop->show();
	}
	const auto windowHandle = reinterpret_cast<HWND>(window->winId());
	const auto backdropHandle = reinterpret_cast<HWND>(
		tracker.backdrop->winId());
	if (windowHandle && backdropHandle) {
		SetWindowPos(
			backdropHandle,
			windowHandle,
			0,
			0,
			0,
			0,
			SWP_NOMOVE
				| SWP_NOSIZE
				| SWP_NOACTIVATE
				| SWP_NOOWNERZORDER
				| SWP_SHOWWINDOW);
		auto windowRect = RECT();
		auto backdropRect = RECT();
		if (GetWindowRect(windowHandle, &windowRect)
			&& GetWindowRect(backdropHandle, &backdropRect)) {
			tracker.insets.left = backdropRect.left - windowRect.left;
			tracker.insets.top = backdropRect.top - windowRect.top;
			tracker.insets.right = windowRect.right - backdropRect.right;
			tracker.insets.bottom = windowRect.bottom - backdropRect.bottom;
			tracker.insets.valid = true;
		}
	}
}



void DestroyTracker(std::unique_ptr<Tracker> &tracker) {
	if (!tracker) {
		return;
	}
	RestoreProtection(*tracker);
	if (tracker->backdrop) {
		tracker->backdrop->hide();
		tracker->backdrop.reset();
	}
	tracker.reset();
}

void Tick() {
	auto &state = TrackerState();
	if (!state.enabled.current()) {
		return;
	}
	for (auto &tracker : state.trackers) {
		if (!tracker) {
			continue;
		}
		auto window = tracker->window.data();
		if (!window) {
			DestroyTracker(tracker);
			continue;
		}
		if (!window->isVisible() || window->isMinimized()) {
			HideBackdrop(*tracker);
			continue;
		}
		EnsureProtection(*tracker, window);
		if (tracker->inSizeMove && tracker->insets.valid) {
			SyncNativeBackdropGeometry(*tracker);
		} else {
			SyncBackdropGeometry(*tracker, window);
		}
	}
	state.trackers.erase(
		std::remove_if(
			state.trackers.begin(),
			state.trackers.end(),
			[](const auto &tracker) { return !tracker; }),
		state.trackers.end());
}

void AddTracker(not_null<QWidget*> window) {
	auto &state = TrackerState();
	const auto already = std::any_of(
		state.trackers.begin(),
		state.trackers.end(),
		[&](const auto &tracker) {
			return tracker && tracker->window.data() == window.get();
		});
	if (already) {
		return;
	}
	auto tracker = std::make_unique<Tracker>();
	tracker->window = window.get();
	const auto raw = tracker.get();
	base::install_event_filter(
		window,
		[raw](not_null<QEvent*> event) {
			const auto type = event->type();
			if (type == QEvent::Hide) {
				HideBackdrop(*raw);
			} else if (type == QEvent::Move || type == QEvent::Resize) {
				const auto window = raw->window.data();
				if (window
					&& window->isVisible()
					&& !window->isMinimized()) {
					if (raw->insets.valid) {
						SyncNativeBackdropGeometry(*raw);
					} else {
						SyncBackdropGeometry(*raw, window);
					}
				} else {
					HideBackdrop(*raw);
				}
			} else if (type == QEvent::Show
				|| type == QEvent::WindowStateChange
				|| type == QEvent::ZOrderChange
				|| type == QEvent::ActivationChange) {
				const auto window = raw->window.data();
				if (window
					&& window->isVisible()
					&& !window->isMinimized()) {
					if (raw->inSizeMove
						&& raw->insets.valid
						&& type != QEvent::WindowStateChange) {
						SyncNativeBackdropGeometry(*raw);
					} else {
						SyncBackdropGeometry(*raw, window);
					}
				} else {
					HideBackdrop(*raw);
				}
			}
			return base::EventFilterResult::Continue;
		},
		tracker->filterLifetime);
	EnsureNativeFilter(state);
	state.trackers.push_back(std::move(tracker));
	const auto added = state.trackers.back().get();
	const auto addedWindow = added->window.data();
	if (addedWindow
		&& addedWindow->isVisible()
		&& !addedWindow->isMinimized()) {
		SyncBackdropGeometry(*added, addedWindow);
	}
}

void EnsureTimer() {
	auto &state = TrackerState();
	if (!state.timer) {
		state.timer = new QTimer(qApp);
		state.timer->setInterval(kTickInterval);
		QObject::connect(
			state.timer,
			&QTimer::timeout,
			qApp,
			[] { Tick(); });
	}
	if (!state.timer->isActive()) {
		state.timer->start();
	}
}

void ApplyEnabledState(bool enabled) {
	auto &state = TrackerState();
	if (enabled) {
		EnsureTimer();
		for (const auto &window : state.windows) {
			if (window) {
				AddTracker(window);
			}
		}
	} else {
		for (auto &tracker : state.trackers) {
			DestroyTracker(tracker);
		}
		state.trackers.clear();
		if (state.timer) {
			state.timer->stop();
		}
		RemoveNativeFilter(state);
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

void AddMainMenuToggle(not_null<Ui::VerticalLayout*> menu) {
	if (!Supported()) {
		return;
	}
	const auto button = Settings::AddButtonWithIcon(
		menu,
		rpl::single(Localization::Tr(
			Localization::String::MainMenuHiderTitle)),
		st::mainMenuButton,
		{ &st::menuIconStealth });
	button->toggleOn(CaptureBlurValue());
	button->toggledChanges(
	) | rpl::on_next([=](bool enabled) {
		SetCaptureBlurEnabled(enabled);
	}, button->lifetime());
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
		EnsureTimer();
		AddTracker(window);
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
	for (auto &tracker : state.trackers) {
		if (tracker && tracker->window.data() == window) {
			DestroyTracker(tracker);
		}
	}
	state.trackers.erase(
		std::remove_if(
			state.trackers.begin(),
			state.trackers.end(),
			[](const auto &tracker) { return !tracker; }),
		state.trackers.end());
	if (state.windows.empty()) {
		RemoveNativeFilter(state);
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
			u"capture"_q,
			u"blur"_q,
			u"screen"_q,
			u"vibegram"_q,
			u"стрим"_q,
			u"размытие"_q,
		},
	});
	builder.addDividerText(rpl::single(Localization::Tr(
		Localization::String::StreamerCaptureAbout)));
	builder.addSkip();
}

} // namespace Mod::StreamerMode
