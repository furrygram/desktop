/*
This file is part of a custom tdesktop modification.
It is kept outside the official Telegram source tree.
*/
#include "mod/idlookup/mod_idlookup.h"

#include "mod/localization/mod_localization.h"
#include "mod/userlookup/mod_user_lookup.h"

#include "base/qthelp_regex.h"
#include "base/unique_qptr.h"
#include "base/weak_ptr.h"
#include "data/data_peer.h"
#include "data/data_user.h"
#include "info/profile/info_profile_values.h"
#include "lang/lang_keys.h"
#include "mainwidget.h"
#include "rpl/rpl.h"
#include "ui/effects/ripple_animation.h"
#include "ui/qt_object_factory.h"
#include "ui/rect.h"
#include "ui/text/text.h"
#include "ui/text/text_entity.h"
#include "ui/userpic_view.h"
#include "ui/widgets/menu/menu_item_base.h"
#include "ui/widgets/popup_menu.h"
#include "window/window_session_controller.h"

#include "styles/style_calls.h"
#include "styles/style_chat.h"

#include <QtCore/QPointer>
#include <QtCore/QString>
#include <QtGui/QCursor>
#include <QtGui/QKeyEvent>
#include <QtGui/QPainter>

#include <algorithm>
#include <cstdint>
#include <memory>
#include <vector>

namespace Mod::IdLookup {
namespace {

using Localization::String;

constexpr auto kUserpicCacheLimit = 64;

struct UserpicCacheEntry {
	PeerData *peer = nullptr;
	Ui::PeerUserpicView view;
};

[[nodiscard]] Ui::PeerUserpicView &UserpicViewFor(not_null<PeerData*> peer) {
	static auto entries = std::vector<UserpicCacheEntry>();
	const auto it = std::find_if(
		entries.begin(),
		entries.end(),
		[=](const UserpicCacheEntry &entry) {
			return entry.peer == peer.get();
		});
	if (it != entries.end()) {
		if (it != entries.begin()) {
			std::rotate(entries.begin(), it, it + 1);
		}
		return entries.front().view;
	}
	if (int(entries.size()) == kUserpicCacheLimit) {
		entries.pop_back();
	}
	entries.insert(entries.begin(), UserpicCacheEntry{
		.peer = peer.get(),
	});
	return entries.front().view;
}

class IdPreviewAction final : public Ui::Menu::ItemBase {
public:
	IdPreviewAction(
		not_null<Ui::Menu::Menu*> parent,
		const style::PopupMenu &st,
		not_null<Window::SessionController*> controller);

	void setPeer(not_null<UserData*> user);
	void setStatus(String status);

	void handleKeyPress(not_null<QKeyEvent*> e) override;

protected:
	QPoint prepareRippleStartPosition() const override;
	QImage prepareRippleMask() const override;

	int contentHeight() const override;

private:
	void refresh();
	void paint(QPainter &p);

	const style::Menu &_st;
	Window::SessionController *_controller = nullptr;
	UserData *_peer = nullptr;
	QString _name;
	QString _status;
	Ui::Text::String _above;
	Ui::Text::String _below;
	int _belowWidth = 0;
	const int _height = 0;
};

IdPreviewAction::IdPreviewAction(
		not_null<Ui::Menu::Menu*> parent,
		const style::PopupMenu &st,
		not_null<Window::SessionController*> controller)
: ItemBase(parent, st.menu)
, _st(st.menu)
, _controller(controller.get())
, _status(Localization::Tr(String::IdLookupLoading))
, _height(rect::m::sum::v(st::groupCallJoinAsPadding)
	+ st::groupCallJoinAsPhotoSize) {
	setAcceptBoth(true);
	fitToMenuWidth();
	setActionTriggered([=] {
		if (!_peer) {
			return;
		}
		_controller->showPeerInfo(_peer);
	});
	paintRequest() | rpl::on_next([=] {
		auto p = QPainter(this);
		paint(p);
	}, lifetime());
	enableMouseSelecting();
	refresh();
}

void IdPreviewAction::setPeer(not_null<UserData*> user) {
	_peer = user;
	_name = user->name();
	Info::Profile::NameValue(user) | rpl::on_next([=](const QString &name) {
		_name = name;
		refresh();
	}, lifetime());
	refresh();
}

void IdPreviewAction::setStatus(String status) {
	_peer = nullptr;
	_name.clear();
	_status = Localization::Tr(status);
	refresh();
}

void IdPreviewAction::refresh() {
	const auto &padding = st::groupCallJoinAsPadding;
	const auto textLeft = padding.left()
		+ st::groupCallJoinAsPhotoSize
		+ padding.left();
	const auto options = kDefaultTextOptions;
	const auto subtitle = _peer
		? tr::lng_context_view_profile(tr::now)
		: _status;
	_above.setMarkedText(_st.itemStyle, { _name }, options);
	_below.setMarkedText(_st.itemStyle, { subtitle }, options);
	const auto w = std::clamp(
		textLeft + _below.maxWidth() + padding.right(),
		_st.widthMin,
		_st.widthMax);
	setMinWidth(w);
	_belowWidth = w - (_peer ? textLeft : 0) - padding.right();
	update();
}

void IdPreviewAction::paint(QPainter &p) {
	const auto peer = _peer;
	const auto selected = isSelected() && peer;
	const auto height = contentHeight();
	if (selected && _st.itemBgOver->c.alpha() < 255) {
		p.fillRect(0, 0, width(), height, _st.itemBg);
	}
	p.fillRect(0, 0, width(), height, selected ? _st.itemBgOver : _st.itemBg);
	if (isEnabled()) {
		paintRipple(p, 0, 0);
	}

	const auto &padding = st::groupCallJoinAsPadding;
	const auto textLeft = padding.left()
		+ st::groupCallJoinAsPhotoSize
		+ padding.left();
	if (peer) {
		peer->paintUserpic(
			p,
			UserpicViewFor(peer),
			padding.left(),
			padding.top(),
			st::groupCallJoinAsPhotoSize);
		p.setPen(selected ? _st.itemFgOver : _st.itemFg);
		_above.drawLeftElided(
			p,
			textLeft,
			st::groupCallJoinAsTextTop,
			width() - textLeft - padding.right(),
			width());
		p.setPen(selected ? _st.itemFgShortcutOver : _st.itemFgShortcut);
		_below.drawLeftElided(
			p,
			textLeft,
			st::groupCallJoinAsNameTop,
			_belowWidth,
			width());
	} else {
		p.setPen(selected ? _st.itemFgShortcutOver : _st.itemFgShortcut);
		const auto w = width() - rect::m::sum::h(padding);
		_below.draw(p, Ui::Text::PaintContext{
			.position = QPoint(
				padding.left(),
				(height - _below.countHeight(w)) / 2),
			.outerWidth = w,
			.availableWidth = w,
			.align = style::al_center,
			.elisionLines = 2,
		});
	}
}

QPoint IdPreviewAction::prepareRippleStartPosition() const {
	return mapFromGlobal(QCursor::pos());
}

QImage IdPreviewAction::prepareRippleMask() const {
	return Ui::RippleAnimation::RectMask(size());
}

int IdPreviewAction::contentHeight() const {
	return _height;
}

void IdPreviewAction::handleKeyPress(not_null<QKeyEvent*> e) {
	if (!isSelected() || !_peer) {
		return;
	}
	const auto key = e->key();
	if (key == Qt::Key_Enter || key == Qt::Key_Return) {
		setClicked(Ui::Menu::TriggeredSource::Keyboard);
	}
}

void ResolveIdForPreview(
		base::weak_ptr<Window::SessionController> weak,
		QPointer<Ui::PopupMenu> menu,
		QPointer<IdPreviewAction> preview,
		std::uint64_t id) {
	const auto strong = weak.get();
	if (!strong || !preview) {
		return;
	}
	UserLookup::ResolveUserById(
		&strong->session(),
		id,
		[=](UserLookup::LookupResult result, UserData *user) {
			if (!preview || !menu || !menu->isVisible()) {
				return;
			}
			if (result == UserLookup::LookupResult::Found && user) {
				preview->setPeer(user);
			} else if (result == UserLookup::LookupResult::NotFound) {
				preview->setStatus(String::IdLookupNotFound);
			} else if (result == UserLookup::LookupResult::Blocked) {
				preview->setStatus(String::IdLookupBlocked);
			} else if (result == UserLookup::LookupResult::Timeout) {
				preview->setStatus(String::IdLookupTimeout);
			} else if (result == UserLookup::LookupResult::AuthError) {
				preview->setStatus(String::IdLookupAuthError);
			} else if (result == UserLookup::LookupResult::RateLimited) {
				preview->setStatus(String::IdLookupRateLimited);
			} else {
				preview->setStatus(String::IdLookupFailed);
			}
		});
}

bool OpenById(not_null<Window::SessionController*> controller, std::uint64_t id) {
	const auto menu = Ui::CreateChild<Ui::PopupMenu>(
		controller->content(),
		st::popupMenuWithIcons);
	auto preview = base::make_unique_q<IdPreviewAction>(
		menu->menu(),
		menu->st(),
		controller);
	const auto previewRaw = preview.get();
	menu->addAction(std::move(preview));
	menu->popup(QCursor::pos());
	ResolveIdForPreview(
		base::make_weak(controller.get()),
		QPointer<Ui::PopupMenu>(menu),
		QPointer<IdPreviewAction>(previewRaw),
		id);
	return true;
}

} // namespace

bool OpenByLocalUrl(
		Window::SessionController *controller,
		const qthelp::RegularExpressionMatch &match,
		const QVariant &context) {
	if (!controller) {
		return false;
	}
	auto ok = false;
	const auto id = match->captured(1).toULongLong(&ok);
	if (!ok || !id) {
		return false;
	}
	return OpenById(controller, id);
}

} // namespace Mod::IdLookup
