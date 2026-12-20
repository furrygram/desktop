/*
This file is part of a custom tdesktop modification.
It is kept outside the official Telegram source tree.
*/
#include "mod/streamermode/mod_streamermode.h"

#include "base/event_filter.h"
#include "mod/localization/mod_localization.h"
#include "settings.h"
#include "settings/settings_builder.h"
#include "ui/widgets/rp_window.h"

#include "styles/style_settings.h"
#include "styles/style_widgets.h"

#include <QtCore/QDir>
#include <QtCore/QFile>
#include <QtCore/QPointer>
#include <QtCore/QTimer>
#include <QtGui/QImage>
#include <QtGui/QPainter>
#include <QtGui/QPainterPath>
#include <QtGui/QPixmap>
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

	void setBlurred(QImage image) {
		_image = std::move(image);
		update();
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
		if (_image.isNull()) {
			p.fillRect(rect(), QColor(24, 26, 30));
			return;
		}
		p.setRenderHint(QPainter::SmoothPixmapTransform, true);
		p.drawImage(rect(), _image);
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

	QImage _image;
	int _radius = 0;
};

struct Tracker {
	QPointer<QWidget> window;
	HWND hwnd = nullptr;
	DWORD previousAffinity = WDA_NONE;
	bool protectedWindow = false;
	std::unique_ptr<BlurBackdrop> backdrop;
	rpl::lifetime filterLifetime;
};

struct State {
	State()
	: enabled(LoadEnabled()) {
	}
	rpl::variable<bool> enabled;
	std::vector<QPointer<QWidget>> windows;
	std::vector<std::unique_ptr<Tracker>> trackers;
	QTimer *timer = nullptr;
};

[[nodiscard]] State &TrackerState() {
	static auto result = new State();
	return *result;
}

[[nodiscard]] QImage BlurImage(const QImage &source) {
	if (source.isNull() || source.width() < 8 || source.height() < 8) {
		return source;
	}
	const auto smallWidth = std::max(8, source.width() / 24);
	const auto smallHeight = std::max(8, source.height() / 24);
	const auto small = source.scaled(
		smallWidth,
		smallHeight,
		Qt::IgnoreAspectRatio,
		Qt::SmoothTransformation);
	return small.scaled(
		source.size(),
		Qt::IgnoreAspectRatio,
		Qt::SmoothTransformation);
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
	}
}

void RefreshBackdropImage(Tracker &tracker, QWidget *window) {
	if (!tracker.backdrop) {
		return;
	}
	const auto frame = VisibleFrame(window);
	if (frame.isEmpty()) {
		return;
	}
	const auto snapshot = window->grab(frame);
	if (!snapshot.isNull()) {
		tracker.backdrop->setBlurred(BlurImage(snapshot.toImage()));
	}
}

void UpdateBackdrop(Tracker &tracker, QWidget *window) {
	SyncBackdropGeometry(tracker, window);
	RefreshBackdropImage(tracker, window);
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
		UpdateBackdrop(*tracker, window);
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
			} else if (type == QEvent::Move
				|| type == QEvent::Resize
				|| type == QEvent::Show
				|| type == QEvent::WindowStateChange
				|| type == QEvent::ZOrderChange
				|| type == QEvent::ActivationChange) {
				const auto window = raw->window.data();
				if (window
					&& window->isVisible()
					&& !window->isMinimized()) {
					SyncBackdropGeometry(*raw, window);
				} else {
					HideBackdrop(*raw);
				}
			}
			return base::EventFilterResult::Continue;
		},
		tracker->filterLifetime);
	state.trackers.push_back(std::move(tracker));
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
