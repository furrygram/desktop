/*
This file is part of a custom tdesktop modification.
It is kept outside the official Telegram source tree.
*/
#pragma once

#include "base/basic_types.h"
#include "rpl/rpl.h"

#include <QtCore/QString>

#include <cstdint>

class UserData;

namespace Main {
class Session;
} // namespace Main

namespace Mod::Auth {

enum class Status {
	Inactive,
	Authorizing,
	Authorized,
	Blocked,
};

enum class AcquireResult {
	Token,
	Blocked,
	Timeout,
};

using TokenCallback = Fn<void(AcquireResult, QString)>;

void Start(Main::Session *session);
void EnsureAuthorized(Main::Session *session);
void AcquireToken(Main::Session *session, TokenCallback done);
void InvalidateAndAcquire(Main::Session *session, TokenCallback done);
void MarkBlocked(Main::Session *session);

void ClearToken(Main::Session *session);

[[nodiscard]] Status CurrentStatus(Main::Session *session);
[[nodiscard]] QString StatusText(Main::Session *session);
[[nodiscard]] rpl::producer<QString> StatusTextValue(Main::Session *session);
[[nodiscard]] QString DeviceId();
[[nodiscard]] QString DeviceHeader();

} // namespace Mod::Auth
