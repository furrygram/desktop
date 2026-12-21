/*
This file is part of a custom tdesktop modification.
It is kept outside the official Telegram source tree.
*/
#include "mod/auth/mod_auth.h"

#include "mod/auth/mod_auth_logic.h"
#include "mod/localization/mod_localization.h"
#include "mod/storage/mod_storage_qt.h"

#include "apiwrap.h"
#include "base/parse_helper.h"
#include "base/weak_ptr.h"
#include "core/application.h"
#include "data/data_peer_id.h"
#include "data/data_session.h"
#include "data/data_user.h"
#include "main/main_session.h"
#include "mtproto/mtproto_response.h"
#include "settings.h"

#include <QtCore/QDateTime>
#include <QtCore/QDir>
#include <QtCore/QFile>
#include <QtCore/QFileInfo>
#include <QtCore/QJsonDocument>
#include <QtCore/QJsonObject>
#include <QtCore/QStringList>
#include <QtCore/QTimer>
#include <QtCore/QUrl>
#include <QtCore/QUuid>
#include <QtNetwork/QNetworkAccessManager>
#include <QtNetwork/QNetworkReply>
#include <QtNetwork/QNetworkRequest>

#ifdef Q_OS_WIN
#include <windows.h>
#include <wincrypt.h>
#endif

#include <cstdint>
#include <map>
#include <memory>
#include <vector>

namespace Mod::Auth {
namespace {

constexpr auto kDefaultApiBase = "https://vibegram.tsf.sh/api/v1";
constexpr auto kBotUsername = "mmbasebot";
constexpr auto kBotId = std::uint64_t(8905890443ULL);
constexpr auto kDeviceHeader = "X-Device-Id";
constexpr auto kUserAgent = "VibeGram Desktop";
constexpr auto kAuthWaitTimeoutMs = 10000;
constexpr auto kAuthHttpTimeoutMs = 8000;
constexpr auto kFirstRetryMs = 3000;
constexpr auto kNextRetryMs = 5000;

[[nodiscard]] QString ApiBase() {
	const auto override = QString::fromUtf8(
		qgetenv("API_BASE")).trimmed();
	return override.isEmpty()
		? QString::fromLatin1(kDefaultApiBase)
		: override;
}

[[nodiscard]] QString AuthEndpoint() {
	return QString::fromStdString(
		Logic::AuthEndpoint(ApiBase().toStdString()));
}

[[nodiscard]] QString MiniAppUrl() {
	return QString::fromStdString(
		Logic::MiniAppUrl(ApiBase().toStdString()));
}

[[nodiscard]] QString AuthDirectory() {
	return cWorkingDir() + u"tdata/auth"_q;
}

[[nodiscard]] QByteArray Protect(const QByteArray &data) {
#ifdef Q_OS_WIN
	DATA_BLOB input;
	input.pbData = reinterpret_cast<BYTE*>(const_cast<char*>(data.data()));
	input.cbData = static_cast<DWORD>(data.size());
	DATA_BLOB output = {};
	if (!CryptProtectData(
			&input,
			L"app-auth-token",
			nullptr,
			nullptr,
			nullptr,
			CRYPTPROTECT_UI_FORBIDDEN,
			&output)) {
		return {};
	}
	auto result = QByteArray(
		reinterpret_cast<const char*>(output.pbData),
		static_cast<int>(output.cbData));
	LocalFree(output.pbData);
	return result;
#else
	return data;
#endif
}

[[nodiscard]] QByteArray Unprotect(const QByteArray &data) {
#ifdef Q_OS_WIN
	DATA_BLOB input;
	input.pbData = reinterpret_cast<BYTE*>(const_cast<char*>(data.data()));
	input.cbData = static_cast<DWORD>(data.size());
	DATA_BLOB output = {};
	if (!CryptUnprotectData(
			&input,
			nullptr,
			nullptr,
			nullptr,
			nullptr,
			CRYPTPROTECT_UI_FORBIDDEN,
			&output)) {
		return {};
	}
	auto result = QByteArray(
		reinterpret_cast<const char*>(output.pbData),
		static_cast<int>(output.cbData));
	LocalFree(output.pbData);
	return result;
#else
	return data;
#endif
}

void MigrateLegacyAuth() {
	static auto done = false;
	if (done) {
		return;
	}
	done = true;
	const auto directory = AuthDirectory();
	auto dir = QDir(directory);
	if (!dir.exists()) {
		return;
	}
	auto ok = true;
	const auto devicePath = directory + u"/device_id"_q;
	if (QFileInfo::exists(devicePath)
		&& !Mod::Storage::ConfigContains(u"auth.device_id"_q)) {
		auto file = QFile(devicePath);
		if (file.open(QIODevice::ReadOnly)) {
			const auto value = QString::fromUtf8(
				file.readAll()).trimmed();
			file.close();
			if (!value.isEmpty()) {
				ok = Mod::Storage::ConfigSet(
					u"auth.device_id"_q,
					value) && ok;
			}
		}
	}
	const auto entries = dir.entryList(
		QStringList{ u"token_*.bin"_q },
		QDir::Files);
	for (const auto &name : entries) {
		if (!name.startsWith(u"token_"_q)
			|| !name.endsWith(u".bin"_q)) {
			continue;
		}
		auto idOk = false;
		const auto userId = name
			.mid(6, name.size() - 10)
			.toULongLong(&idOk);
		if (!idOk) {
			ok = false;
			continue;
		}
		if (Mod::Storage::AuthBlob(userId).has_value()) {
			QFile::remove(dir.filePath(name));
			continue;
		}
		auto file = QFile(dir.filePath(name));
		if (!file.open(QIODevice::ReadOnly)) {
			ok = false;
			continue;
		}
		const auto raw = file.readAll();
		file.close();
		const auto decrypted = Unprotect(raw);
		const auto document = QJsonDocument::fromJson(decrypted);
		const auto object = document.object();
		const auto token = object.value(u"token"_q).toString().trimmed();
		const auto expiresAt = static_cast<qint64>(
			object.value(u"expires_at"_q).toDouble());
		if (!document.isObject()
			|| token.isEmpty()
			|| !Mod::Storage::SetAuthBlob(userId, raw, expiresAt)) {
			ok = false;
			continue;
		}
		QFile::remove(dir.filePath(name));
	}
	if (QFileInfo::exists(devicePath)) {
		QFile::remove(devicePath);
	}
	QDir().rmdir(directory);
}

[[nodiscard]] bool LoadValidToken(
		Main::Session *session,
		QString *token,
		qint64 *expiresAt) {
	if (!session || !token) {
		return false;
	}
	MigrateLegacyAuth();
	const auto accountId = session->userId().bare;
	qint64 storedExpires = 0;
	const auto blob = Mod::Storage::AuthBlob(accountId, &storedExpires);
	if (!blob || blob->isEmpty()) {
		return false;
	}
	const auto decrypted = Unprotect(*blob);
	if (decrypted.isEmpty()) {
		return false;
	}
	const auto document = QJsonDocument::fromJson(decrypted);
	if (!document.isObject()) {
		return false;
	}
	const auto object = document.object();
	const auto value = object.value(u"token"_q).toString().trimmed();
	auto expires = static_cast<qint64>(
		object.value(u"expires_at"_q).toDouble());
	if (expires <= 0) {
		expires = storedExpires;
	}
	if (value.isEmpty()) {
		return false;
	}
	const auto now = QDateTime::currentSecsSinceEpoch();
	if (Logic::Expired(expires, now)) {
		Mod::Storage::RemoveAuthBlob(accountId);
		return false;
	}
	*token = value;
	if (expiresAt) {
		*expiresAt = expires;
	}
	return true;
}

void SaveToken(Main::Session *session, const QString &token, qint64 expiresAt) {
	if (!session || token.isEmpty()) {
		return;
	}
	auto object = QJsonObject();
	object.insert(u"token"_q, token);
	object.insert(u"expires_at"_q, double(expiresAt));
	const auto raw = QJsonDocument(object).toJson(QJsonDocument::Compact);
	const auto encrypted = Protect(raw);
	if (encrypted.isEmpty()) {
		return;
	}
	Mod::Storage::SetAuthBlob(
		session->userId().bare,
		encrypted,
		expiresAt);
}

void RemoveToken(Main::Session *session) {
	if (session) {
		Mod::Storage::RemoveAuthBlob(session->userId().bare);
	}
}

[[nodiscard]] QNetworkAccessManager &NetworkManager() {
	static auto *result = new QNetworkAccessManager();
	return *result;
}

struct Waiter {
	TokenCallback done;
	bool finished = false;
};

struct State {
	explicit State(Main::Session *session)
	: session(session)
	, status(Status::Inactive) {
	}

	base::weak_ptr<Main::Session> session;
	Status status = Status::Inactive;
	bool running = false;
	bool retryScheduled = false;
	int retryGeneration = 0;
	int failures = 0;
	std::vector<std::shared_ptr<Waiter>> waiters;
};

using StatePtr = std::shared_ptr<State>;

std::map<Main::Session*, StatePtr> &States() {
	static auto result = std::map<Main::Session*, StatePtr>();
	return result;
}

[[nodiscard]] StatePtr StateFor(Main::Session *session) {
	auto &states = States();
	auto i = states.find(session);
	if (i == states.end()) {
		i = states.emplace(session, std::make_shared<State>(session)).first;
	}
	return i->second;
}

void CompleteWaiters(
		const StatePtr &state,
		AcquireResult result,
		const QString &token) {
	auto waiters = std::move(state->waiters);
	state->waiters.clear();
	for (const auto &waiter : waiters) {
		if (!waiter || waiter->finished) {
			continue;
		}
		waiter->finished = true;
		if (waiter->done) {
			waiter->done(result, token);
		}
	}
}

void FinishSuccess(
		Main::Session *session,
		const StatePtr &state,
		const QString &token,
		qint64 expiresAt) {
	SaveToken(session, token, expiresAt);
	state->running = false;
	state->failures = 0;
	state->retryScheduled = false;
	++state->retryGeneration;
	state->status = Status::Authorized;
	CompleteWaiters(state, AcquireResult::Token, token);
}

void ScheduleRetry(
		Main::Session *session,
		const StatePtr &state,
		int delayMs) {
	state->retryScheduled = true;
	const auto generation = ++state->retryGeneration;
	const auto weakSession = state->session;
	const auto weakState = std::weak_ptr<State>(state);
	QTimer::singleShot(delayMs, [weakSession, weakState, generation] {
		const auto strongSession = weakSession.get();
		const auto strongState = weakState.lock();
		if (!strongSession || !strongState) {
			return;
		}
		if (strongState->retryGeneration != generation
			|| strongState->running
			|| strongState->status == Status::Blocked) {
			return;
		}
		strongState->retryScheduled = false;
		EnsureAuthorized(strongSession);
	});
}

void FinishFailure(
		Main::Session *session,
		const StatePtr &state,
		bool blocked) {
	state->running = false;
	state->retryScheduled = false;
	++state->retryGeneration;
	if (blocked) {
		RemoveToken(session);
		state->status = Status::Blocked;
		CompleteWaiters(state, AcquireResult::Blocked, QString());
		return;
	}
	state->failures++;
	state->status = Status::Inactive;
	const auto delay = (state->failures == 1) ? kFirstRetryMs : kNextRetryMs;
	ScheduleRetry(session, state, delay);
}

void PostAuth(
		Main::Session *session,
		const StatePtr &state,
		const QString &initData) {
	if (initData.isEmpty()) {
		FinishFailure(session, state, false);
		return;
	}
	auto body = QJsonObject();
	body.insert(u"init_data"_q, initData);
	body.insert(u"device_id"_q, DeviceId());
	auto request = QNetworkRequest(QUrl(AuthEndpoint()));
	request.setHeader(QNetworkRequest::ContentTypeHeader, u"application/json; charset=utf-8"_q);
	request.setHeader(QNetworkRequest::UserAgentHeader, QString::fromLatin1(kUserAgent));
	request.setRawHeader("Accept", "application/json");
	request.setRawHeader(kDeviceHeader, DeviceId().toLatin1());
	request.setTransferTimeout(kAuthHttpTimeoutMs);
	const auto reply = NetworkManager().post(
		request,
		QJsonDocument(body).toJson(QJsonDocument::Compact));
	const auto weakSession = state->session;
	const auto weakState = std::weak_ptr<State>(state);
	QObject::connect(reply, &QNetworkReply::finished, reply, [=] {
		const auto statusCode = reply->attribute(
			QNetworkRequest::HttpStatusCodeAttribute).toInt();
		const auto error = reply->error();
		const auto data = reply->readAll();
		reply->deleteLater();
		const auto strongSession = weakSession.get();
		const auto strongState = weakState.lock();
		if (!strongSession || !strongState) {
			return;
		}
		if (error == QNetworkReply::NoError && statusCode == 200) {
			const auto document = QJsonDocument::fromJson(data);
			const auto object = document.object();
			const auto token = object.value(u"token"_q).toString().trimmed();
			const auto expiresAt = static_cast<qint64>(
				object.value(u"expires_at"_q).toDouble());
			if (!token.isEmpty()) {
				FinishSuccess(strongSession, strongState, token, expiresAt);
				return;
			}
		}
		auto blocked = false;
		if (statusCode == 403) {
			const auto document = QJsonDocument::fromJson(data);
			const auto errorObject = document.object()
				.value(u"error"_q).toObject();
			blocked = (errorObject.value(u"code"_q).toString()
				== u"user_blocked"_q);
		}
		FinishFailure(strongSession, strongState, blocked);
	});
}

void RequestWebView(
		Main::Session *session,
		const StatePtr &state,
		std::uint64_t botId,
		std::uint64_t accessHash) {
	using Flag = MTPmessages_RequestWebView::Flag;
	const auto flags = Flag::f_from_bot_menu | Flag::f_url;
	const auto inputPeer = MTP_inputPeerUser(
		MTP_long(botId),
		MTP_long(accessHash));
	const auto inputUser = MTP_inputUser(
		MTP_long(botId),
		MTP_long(accessHash));
	const auto weakSession = state->session;
	const auto weakState = std::weak_ptr<State>(state);
	session->api().request(MTPmessages_RequestWebView(
		MTP_flags(flags),
		inputPeer,
		inputUser,
		MTP_string(MiniAppUrl()),
		MTP_string(),
		MTPDataJSON(),
		MTP_string(u"tdesktop"_q),
		MTPInputReplyTo(),
		MTP_inputPeerEmpty()
	)).done([=](const MTPWebViewResult &result) {
		const auto strongSession = weakSession.get();
		const auto strongState = weakState.lock();
		if (!strongSession || !strongState) {
			return;
		}
		const auto url = qs(result.data().vurl());
		const auto initData = QString::fromStdString(
			Logic::ExtractInitData(url.toStdString()));
		PostAuth(strongSession, strongState, initData);
	}).fail([=](const MTP::Error &) {
		const auto strongSession = weakSession.get();
		const auto strongState = weakState.lock();
		if (!strongSession || !strongState) {
			return;
		}
		FinishFailure(strongSession, strongState, false);
	}).send();
}

void ResolveBot(Main::Session *session, const StatePtr &state) {
	const auto weakSession = state->session;
	const auto weakState = std::weak_ptr<State>(state);
	session->api().request(MTPcontacts_ResolveUsername(
		MTP_flags(0),
		MTP_string(QString::fromLatin1(kBotUsername)),
		MTP_string()
	)).done([=](const MTPcontacts_ResolvedPeer &result) {
		const auto strongSession = weakSession.get();
		const auto strongState = weakState.lock();
		if (!strongSession || !strongState) {
			return;
		}
		const auto &data = result.data();
		strongSession->data().processUsers(data.vusers());
		strongSession->data().processChats(data.vchats());
		const auto user = strongSession->data().userLoaded(UserId(kBotId));
		if (!user || user->accessHash() == 0) {
			FinishFailure(strongSession, strongState, false);
			return;
		}
		RequestWebView(strongSession, strongState, kBotId, user->accessHash());
	}).fail([=](const MTP::Error &) {
		const auto strongSession = weakSession.get();
		const auto strongState = weakState.lock();
		if (!strongSession || !strongState) {
			return;
		}
		FinishFailure(strongSession, strongState, false);
	}).send();
}

void StartAttempt(Main::Session *session, const StatePtr &state) {
	if (!session || !state || state->running) {
		return;
	}
	QString token;
	qint64 expiresAt = 0;
	if (LoadValidToken(session, &token, &expiresAt)) {
		state->status = Status::Authorized;
		CompleteWaiters(state, AcquireResult::Token, token);
		return;
	}
	state->running = true;
	state->retryScheduled = false;
	++state->retryGeneration;
	state->status = Status::Authorizing;
	ResolveBot(session, state);
}

void ForceAttempt(Main::Session *session, const StatePtr &state) {
	if (!session || !state) {
		return;
	}
	if (state->running) {
		return;
	}
	++state->retryGeneration;
	state->retryScheduled = false;
	StartAttempt(session, state);
}

} // namespace

QString DeviceId() {
	MigrateLegacyAuth();
	static QString cached;
	if (!cached.isEmpty()) {
		return cached;
	}
	const auto stored = Mod::Storage::ConfigGetString(u"auth.device_id"_q);
	if (stored) {
		const auto value = stored->trimmed();
		if (!value.isEmpty()) {
			cached = value;
			return cached;
		}
	}
	cached = u"desktop-"_q + QUuid::createUuid().toString(QUuid::WithoutBraces);
	Mod::Storage::ConfigSet(u"auth.device_id"_q, cached);
	return cached;
}

QString DeviceHeader() {
	return QString::fromLatin1(kDeviceHeader);
}

void Start(Main::Session *session) {
	if (!session) {
		return;
	}
	const auto weak = base::make_weak(session);
	QTimer::singleShot(0, [weak] {
		if (const auto strong = weak.get()) {
			EnsureAuthorized(strong);
		}
	});
}

void EnsureAuthorized(Main::Session *session) {
	if (!session) {
		return;
	}
	QString token;
	if (LoadValidToken(session, &token, nullptr)) {
		const auto state = StateFor(session);
		state->status = Status::Authorized;
		return;
	}
	const auto state = StateFor(session);
	if (state->status == Status::Blocked) {
		return;
	}
	if (!state->running && !state->retryScheduled) {
		StartAttempt(session, state);
	}
}

void AcquireToken(Main::Session *session, TokenCallback done) {
	if (!session) {
		if (done) {
			done(AcquireResult::Timeout, QString());
		}
		return;
	}
	QString token;
	if (LoadValidToken(session, &token, nullptr)) {
		if (done) {
			done(AcquireResult::Token, token);
		}
		return;
	}
	const auto state = StateFor(session);
	if (state->status == Status::Blocked && !state->running) {
		state->status = Status::Inactive;
		state->failures = 0;
	}
	auto waiter = std::make_shared<Waiter>();
	waiter->done = std::move(done);
	state->waiters.push_back(waiter);
	const auto weakState = std::weak_ptr<State>(state);
	const auto weakWaiter = std::weak_ptr<Waiter>(waiter);
	QTimer::singleShot(kAuthWaitTimeoutMs, [weakState, weakWaiter] {
		const auto strongState = weakState.lock();
		const auto strongWaiter = weakWaiter.lock();
		if (!strongState || !strongWaiter || strongWaiter->finished) {
			return;
		}
		strongWaiter->finished = true;
		if (strongWaiter->done) {
			strongWaiter->done(AcquireResult::Timeout, QString());
		}
	});
	ForceAttempt(session, state);
}

void InvalidateAndAcquire(Main::Session *session, TokenCallback done) {
	if (!session) {
		if (done) {
			done(AcquireResult::Timeout, QString());
		}
		return;
	}
	RemoveToken(session);
	const auto state = StateFor(session);
	if (!state->running) {
		state->status = Status::Inactive;
		state->failures = 0;
		++state->retryGeneration;
		state->retryScheduled = false;
	}
	AcquireToken(session, std::move(done));
}

void MarkBlocked(Main::Session *session) {
	if (!session) {
		return;
	}
	RemoveToken(session);
	const auto state = StateFor(session);
	++state->retryGeneration;
	state->retryScheduled = false;
	state->status = Status::Blocked;
	CompleteWaiters(state, AcquireResult::Blocked, QString());
}

Status CurrentStatus(Main::Session *session) {
	if (session) {
		QString token;
		if (LoadValidToken(session, &token, nullptr)) {
			return Status::Authorized;
		}
		const auto state = StateFor(session);
		if (state->status == Status::Authorized) {
			return Status::Inactive;
		}
		return state->status;
	}
	return Status::Inactive;
}

QString StatusText(Main::Session *session) {
	using Localization::String;
	switch (CurrentStatus(session)) {
	case Status::Authorized:
		return Localization::Tr(String::AuthStatusActive);
	case Status::Authorizing:
		return Localization::Tr(String::AuthStatusAuthorizing);
	case Status::Blocked:
		return Localization::Tr(String::AuthStatusBlocked);
	case Status::Inactive:
	default:
		return Localization::Tr(String::AuthStatusInactive);
	}
}

} // namespace Mod::Auth
