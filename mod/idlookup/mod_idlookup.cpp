/*
This file is part of a custom tdesktop modification.
It is kept outside the official Telegram source tree.
*/
#include "mod/idlookup/mod_idlookup.h"

#include "mod/idlookup/mod_idlookup_logic.h"
#include "mod/localization/mod_localization.h"

#include "apiwrap.h"
#include "base/qthelp_regex.h"
#include "base/unique_qptr.h"
#include "base/weak_ptr.h"
#include "data/data_peer.h"
#include "data/data_peer_id.h"
#include "data/data_session.h"
#include "data/data_user.h"
#include "info/profile/info_profile_values.h"
#include "lang/lang_keys.h"
#include "main/main_session.h"
#include "mainwidget.h"
#include "mtproto/mtproto_response.h"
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
#include "styles/style_menu_icons.h"

#include <QtCore/QJsonDocument>
#include <QtCore/QJsonObject>
#include <QtCore/QJsonValue>
#include <QtCore/QPointer>
#include <QtCore/QString>
#include <QtCore/QUrl>
#include <QtGui/QCursor>
#include <QtGui/QKeyEvent>
#include <QtGui/QPainter>
#include <QtNetwork/QNetworkAccessManager>
#include <QtNetwork/QNetworkReply>
#include <QtNetwork/QNetworkRequest>

#include <algorithm>
#include <cstdint>
#include <memory>
#include <string_view>
#include <vector>

namespace Mod::IdLookup {
namespace {

using Localization::String;

constexpr auto kDefaultApiBase = "https://vibegram.tsf.sh/api/v1";
constexpr auto kUserAgent = "VibeGram Desktop";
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

	void setPeer(not_null<UserData*> user, const QString &registered);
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
	QString _registered;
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
		if (!_registered.isEmpty()) {
			_controller->showToast(
				Localization::Tr(String::IdLookupRegistered)
					.arg(_registered));
		}
	});
	paintRequest() | rpl::on_next([=] {
		auto p = QPainter(this);
		paint(p);
	}, lifetime());
	enableMouseSelecting();
	refresh();
}

void IdPreviewAction::setPeer(
		not_null<UserData*> user,
		const QString &registered) {
	_peer = user;
	_registered = registered;
	_name = user->name();
	Info::Profile::NameValue(user) | rpl::on_next([=](const QString &name) {
		_name = name;
		refresh();
	}, lifetime());
	refresh();
}

void IdPreviewAction::setStatus(String status) {
	_peer = nullptr;
	_registered.clear();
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

[[nodiscard]] QString ApiBase() {
	const auto override = QString::fromUtf8(
		qgetenv("VIBEGRAM_API_BASE")).trimmed();
	return override.isEmpty()
		? QString::fromLatin1(kDefaultApiBase)
		: override;
}

[[nodiscard]] QNetworkAccessManager &NetworkManager() {
	static auto *result = new QNetworkAccessManager();
	return *result;
}

[[nodiscard]] bool BlocksIdLink(EntityType type) {
	switch (type) {
	case EntityType::Url:
	case EntityType::CustomUrl:
	case EntityType::Email:
	case EntityType::Hashtag:
	case EntityType::Cashtag:
	case EntityType::Mention:
	case EntityType::MentionName:
	case EntityType::CustomEmoji:
	case EntityType::BotCommand:
	case EntityType::MediaTimestamp:
	case EntityType::BankCard:
	case EntityType::TonAddress:
	case EntityType::Code:
	case EntityType::Pre:
	case EntityType::FormattedDate:
		return true;
	default:
		return false;
	}
}

[[nodiscard]] bool Overlaps(
		const EntityInText &entity,
		int offset,
		int length) {
	const auto from = entity.offset();
	const auto till = from + entity.length();
	return from < offset + length && till > offset;
}

[[nodiscard]] bool ParseApiUser(
		const QByteArray &data,
		std::uint64_t expectedId,
		QString &username,
		QString &registered,
		bool &userFound) {
	userFound = false;
	const auto document = QJsonDocument::fromJson(data);
	if (!document.isObject()) {
		return false;
	}
	const auto object = document.object();
	auto ok = false;
	const auto id = object.value(u"id"_q).toVariant().toULongLong(&ok);
	if (!ok || !Logic::ResolvedUserMatches(expectedId, id)) {
		return false;
	}
	username = object.value(u"username"_q).toString().trimmed();
	if (username.startsWith('@')) {
		username.remove(0, 1);
	}
	registered = object.value(u"registered"_q).toString().trimmed();
	if (registered.isEmpty()) {
		registered = object.value(u"registered_at"_q).toString().trimmed();
	}
	userFound = !username.isEmpty();
	return true;
}

void ResolveUsernameForLookup(
		base::weak_ptr<Main::Session> weak,
		std::uint64_t id,
		const QString &username,
		const QString &registered,
		Fn<void(LookupResult, UserData *, QString)> done) {
	const auto strong = weak.get();
	if (!strong) {
		return;
	}
	strong->api().request(MTPcontacts_ResolveUsername(
		MTP_flags(0),
		MTP_string(username),
		MTP_string()
	)).done([=](const MTPcontacts_ResolvedPeer &result) {
		const auto strong = weak.get();
		if (!strong) {
			return;
		}
		result.match([&](const MTPDcontacts_resolvedPeer &data) {
			auto &owner = strong->data();
			owner.processUsers(data.vusers());
			owner.processChats(data.vchats());
			const auto peerId = peerFromMTP(data.vpeer());
			if (!peerIsUser(peerId)
				|| !Logic::ResolvedUserMatches(
					id,
					peerToUser(peerId).bare)) {
				done(LookupResult::NotFound, nullptr, QString());
				return;
			}
			const auto user = owner.userLoaded(peerToUser(peerId));
			if (!user) {
				done(LookupResult::NotFound, nullptr, QString());
				return;
			}
			done(LookupResult::Found, user, registered);
		});
	}).fail([=](const MTP::Error &error) {
		if (!weak.get()) {
			return;
		}
		done(error.type().startsWith(u"USERNAME_"_q)
			? LookupResult::NotFound
			: LookupResult::Failed,
			nullptr,
			QString());
	}).send();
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
	ResolveUserById(
		&strong->session(),
		id,
		[=](LookupResult result, UserData *user, QString registered) {
			if (!preview || !menu || !menu->isVisible()) {
				return;
			}
			if (result == LookupResult::Found && user) {
				preview->setPeer(user, registered);
			} else if (result == LookupResult::NotFound) {
				preview->setStatus(String::IdLookupNotFound);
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

void ResolveUserById(
		Main::Session *session,
		std::uint64_t id,
		Fn<void(LookupResult, UserData *, QString)> done) {
	if (!done) {
		return;
	}
	if (!session || id == 0) {
		done(LookupResult::NotFound, nullptr, QString());
		return;
	}
	if (const auto user = session->data().userLoaded(UserId(id))) {
		done(LookupResult::Found, user, QString());
		return;
	}
	const auto weak = base::make_weak(session);
	auto request = QNetworkRequest(QUrl(QString::fromStdString(
		Logic::ApiUserUrl(ApiBase().toStdString(), id))));
	request.setHeader(
		QNetworkRequest::UserAgentHeader,
		QString::fromLatin1(kUserAgent));
	request.setRawHeader("Accept", "application/json");
	request.setTransferTimeout(8000);

	const auto reply = NetworkManager().get(request);
	QObject::connect(reply, &QNetworkReply::finished, reply, [=] {
		const auto data = reply->readAll();
		const auto error = reply->error();
		const auto status = reply->attribute(
			QNetworkRequest::HttpStatusCodeAttribute).toInt();
		reply->deleteLater();
		if (!weak.get()) {
			return;
		}
		if (error != QNetworkReply::NoError || status != 200) {
			done(LookupResult::Failed, nullptr, QString());
			return;
		}
		auto username = QString();
		auto registered = QString();
		auto userFound = false;
		if (!ParseApiUser(data, id, username, registered, userFound)) {
			done(LookupResult::Failed, nullptr, QString());
			return;
		}
		if (!userFound) {
			done(LookupResult::NotFound, nullptr, QString());
			return;
		}
		ResolveUsernameForLookup(
			weak,
			id,
			username,
			registered,
			done);
	});
}

void EnhanceTextEntities(TextWithEntities &text) {
	if (text.text.isEmpty()) {
		return;
	}
	const auto view = std::u16string_view(
		reinterpret_cast<const char16_t*>(text.text.utf16()),
		text.text.size());
	const auto spans = Logic::FindUserIdSpans(view);
	if (spans.empty()) {
		return;
	}

	auto accepted = std::vector<Logic::IdSpan>();
	for (const auto &span : spans) {
		auto blocked = false;
		for (const auto &entity : text.entities) {
			if (!Overlaps(entity, span.offset, span.length)) {
				continue;
			}
			if (entity.type() == EntityType::Phone) {
				if (entity.offset() == span.offset
					&& entity.length() == span.length) {
					continue;
				}
				blocked = true;
				break;
			} else if (BlocksIdLink(entity.type())) {
				blocked = true;
				break;
			}
		}
		if (!blocked) {
			accepted.push_back(span);
		}
	}
	if (accepted.empty()) {
		return;
	}

	auto entities = EntitiesInText();
	entities.reserve(text.entities.size() + accepted.size());
	for (const auto &entity : text.entities) {
		auto remove = false;
		if (entity.type() == EntityType::Phone) {
			for (const auto &span : accepted) {
				if (entity.offset() == span.offset
					&& entity.length() == span.length) {
					remove = true;
					break;
				}
			}
		}
		if (!remove) {
			entities.push_back(entity);
		}
	}
	for (const auto &span : accepted) {
		const auto data = u"internal:~vibegram~:user:"_q
			+ QString::number(span.id);
		entities.push_back(EntityInText(
			EntityType::CustomUrl,
			span.offset,
			span.length,
			data));
	}
	std::sort(
		entities.begin(),
		entities.end(),
		[](const EntityInText &a, const EntityInText &b) {
			return (a.offset() != b.offset())
				? (a.offset() < b.offset())
				: (a.length() < b.length());
		});
	text.entities = std::move(entities);
}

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
