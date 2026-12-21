/*
This file is part of a custom tdesktop modification.
It is kept outside the official Telegram source tree.
*/
#include "mod/userlookup/mod_user_lookup.h"

#include "mod/auth/mod_auth.h"
#include "mod/userlookup/mod_user_lookup_logic.h"

#include "apiwrap.h"
#include "base/weak_ptr.h"
#include "data/data_peer_id.h"
#include "data/data_session.h"
#include "data/data_user.h"
#include "main/main_session.h"
#include "mtproto/mtproto_response.h"

#include <QtCore/QJsonDocument>
#include <QtCore/QJsonObject>
#include <QtCore/QJsonValue>
#include <QtCore/QString>
#include <QtCore/QTimer>
#include <QtCore/QUrl>
#include <QtNetwork/QNetworkAccessManager>
#include <QtNetwork/QNetworkReply>
#include <QtNetwork/QNetworkRequest>

namespace Mod::UserLookup {
namespace {

constexpr auto kDefaultApiBase = "https://vibegram.tsf.sh/api/v1";
constexpr auto kUserAgent = "VibeGram Desktop";
constexpr auto kApiTimeoutMs = 5000;
constexpr auto kRpcTimeoutMs = 8000;

[[nodiscard]] QString ApiBase() {
	const auto override = QString::fromUtf8(
		qgetenv("API_BASE")).trimmed();
	return override.isEmpty()
		? QString::fromLatin1(kDefaultApiBase)
		: override;
}

[[nodiscard]] QNetworkAccessManager &NetworkManager() {
	static auto *result = new QNetworkAccessManager();
	return *result;
}

[[nodiscard]] bool ParseApiUser(
		const QByteArray &data,
		std::uint64_t expectedId,
		QString &username,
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
	userFound = !username.isEmpty();
	return true;
}

struct ApiReply {
	int status = 0;
	QByteArray body;
	QString errorCode;
	bool timeout = false;
	bool networkError = false;
};

[[nodiscard]] QString ParseErrorCode(const QByteArray &body) {
	const auto document = QJsonDocument::fromJson(body);
	if (!document.isObject()) {
		return {};
	}
	return document.object()
		.value(u"error"_q).toObject()
		.value(u"code"_q).toString();
}

void FetchApi(
		base::weak_ptr<Main::Session> weak,
		std::uint64_t id,
		const QString &token,
		Fn<void(ApiReply)> done) {
	auto request = QNetworkRequest(QUrl(QString::fromStdString(
		Logic::ApiUserUrl(ApiBase().toStdString(), id))));
	request.setHeader(
		QNetworkRequest::UserAgentHeader,
		QString::fromLatin1(kUserAgent));
	request.setRawHeader("Accept", "application/json");
	request.setRawHeader(
		"Authorization",
		QByteArray("Bearer ") + token.toUtf8());
	request.setRawHeader(
		Mod::Auth::DeviceHeader().toLatin1(),
		Mod::Auth::DeviceId().toLatin1());
	request.setTransferTimeout(kApiTimeoutMs);
	const auto reply = NetworkManager().get(request);
	QObject::connect(reply, &QNetworkReply::finished, reply, [=] {
		auto result = ApiReply();
		result.status = reply->attribute(
			QNetworkRequest::HttpStatusCodeAttribute).toInt();
		const auto error = reply->error();
		result.body = reply->readAll();
		result.networkError = (error != QNetworkReply::NoError && error
			!= QNetworkReply::OperationCanceledError
			&& error != QNetworkReply::TimeoutError);
		result.timeout = !result.networkError
			&& result.status == 0
			&& (error == QNetworkReply::OperationCanceledError
				|| error == QNetworkReply::TimeoutError);
		reply->deleteLater();
		if (result.status != 200 && !result.body.isEmpty()) {
			result.errorCode = ParseErrorCode(result.body);
		}
		done(std::move(result));
	});
}

void ResolveUsername(
		base::weak_ptr<Main::Session> weak,
		std::uint64_t id,
		const QString &username,
		Fn<void(LookupResult, UserData *)> done) {
	const auto strong = weak.get();
	if (!strong) {
		return;
	}
	const auto completed = std::make_shared<bool>(false);
	const auto requestId = strong->api().request(MTPcontacts_ResolveUsername(
		MTP_flags(0),
		MTP_string(username),
		MTP_string()
	)).done([=](const MTPcontacts_ResolvedPeer &result) {
		if (*completed) {
			return;
		}
		*completed = true;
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
				done(LookupResult::NotFound, nullptr);
				return;
			}
			const auto user = owner.userLoaded(peerToUser(peerId));
			if (!user) {
				done(LookupResult::NotFound, nullptr);
				return;
			}
			done(LookupResult::Found, user);
		});
	}).fail([=](const MTP::Error &error) {
		if (*completed) {
			return;
		}
		*completed = true;
		if (!weak.get()) {
			return;
		}
		done(error.type().startsWith(u"USERNAME_"_q)
			? LookupResult::NotFound
			: LookupResult::Failed,
			nullptr);
	}).send();
	QTimer::singleShot(kRpcTimeoutMs, [weak, completed, requestId, done] {
		if (*completed) {
			return;
		}
		*completed = true;
		const auto strong = weak.get();
		if (!strong) {
			return;
		}
		strong->api().request(requestId).cancel();
		done(LookupResult::Timeout, nullptr);
	});
}

void RequestApi(
		base::weak_ptr<Main::Session> weak,
		std::uint64_t id,
		const QString &token,
		int attempt,
		Fn<void(LookupResult, UserData *)> done) {
	FetchApi(weak, id, token, [=](ApiReply result) {
		const auto strong = weak.get();
		if (!strong) {
			return;
		}
		if (result.status == 401 && attempt == 0) {
			Mod::Auth::InvalidateAndAcquire(
				strong,
				[=](Mod::Auth::AcquireResult auth, QString newToken) {
					const auto strong = weak.get();
					if (!strong) {
						return;
					}
					if (auth == Mod::Auth::AcquireResult::Blocked) {
						done(LookupResult::Blocked, nullptr);
					} else if (auth != Mod::Auth::AcquireResult::Token
						|| newToken.isEmpty()) {
						done(LookupResult::AuthError, nullptr);
					} else {
						RequestApi(weak, id, newToken, attempt + 1, done);
					}
				});
			return;
		}
		if (result.status == 403 && result.errorCode == u"user_blocked"_q) {
			Mod::Auth::MarkBlocked(strong);
			done(LookupResult::Blocked, nullptr);
			return;
		}
		if (result.status == 429 || result.errorCode == u"rate_limited"_q) {
			done(LookupResult::RateLimited, nullptr);
			return;
		}
		if (result.status == 401) {
			Mod::Auth::ClearToken(strong);
			done(LookupResult::AuthError, nullptr);
			return;
		}
		if (result.timeout) {
			done(LookupResult::Timeout, nullptr);
			return;
		}
		if (result.networkError || result.status != 200) {
			done(LookupResult::Failed, nullptr);
			return;
		}
		auto username = QString();
		auto userFound = false;
		if (!ParseApiUser(result.body, id, username, userFound)) {
			done(LookupResult::Failed, nullptr);
			return;
		}
		if (!userFound) {
			done(LookupResult::NotFound, nullptr);
			return;
		}
		ResolveUsername(weak, id, username, done);
	});
}

} // namespace

void ResolveUserById(
		Main::Session *session,
		std::uint64_t id,
		Fn<void(LookupResult, UserData *)> done) {
	if (!done) {
		return;
	}
	if (!session || id == 0) {
		done(LookupResult::NotFound, nullptr);
		return;
	}
	if (const auto user = session->data().userLoaded(UserId(id))) {
		done(LookupResult::Found, user);
		return;
	}
	const auto weak = base::make_weak(session);
	Mod::Auth::AcquireToken(
		session,
		[=](Mod::Auth::AcquireResult auth, QString token) {
			const auto strong = weak.get();
			if (!strong) {
				return;
			}
			if (auth == Mod::Auth::AcquireResult::Blocked) {
				done(LookupResult::Blocked, nullptr);
			} else if (auth != Mod::Auth::AcquireResult::Token
				|| token.isEmpty()) {
				done(LookupResult::AuthError, nullptr);
			} else {
				RequestApi(weak, id, token, 0, done);
			}
		});
}

} // namespace Mod::UserLookup
