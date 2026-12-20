/*
This file is part of a custom tdesktop modification.
It is kept outside the official Telegram source tree.
*/
#include "mod/userlookup/mod_user_lookup.h"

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
#include <QtCore/QUrl>
#include <QtNetwork/QNetworkAccessManager>
#include <QtNetwork/QNetworkReply>
#include <QtNetwork/QNetworkRequest>

namespace Mod::UserLookup {
namespace {

constexpr auto kDefaultApiBase = "https://vibegram.tsf.sh/api/v1";
constexpr auto kUserAgent = "VibeGram Desktop";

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

void ResolveUsername(
		base::weak_ptr<Main::Session> weak,
		std::uint64_t id,
		const QString &username,
		Fn<void(LookupResult, UserData *)> done) {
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
		if (!weak.get()) {
			return;
		}
		done(error.type().startsWith(u"USERNAME_"_q)
			? LookupResult::NotFound
			: LookupResult::Failed,
			nullptr);
	}).send();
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
			done(LookupResult::Failed, nullptr);
			return;
		}
		auto username = QString();
		auto userFound = false;
		if (!ParseApiUser(data, id, username, userFound)) {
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

} // namespace Mod::UserLookup
