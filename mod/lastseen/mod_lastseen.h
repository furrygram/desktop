/*
This file is part of a custom tdesktop modification.
It is kept outside the official Telegram source tree.
*/
#pragma once

#include "base/basic_types.h"
#include "data/data_lastseen_status.h"

#include <QtCore/QString>

#include <optional>

class UserData;

namespace Mod::LastSeen {

[[nodiscard]] bool ApproximateLastSeenEnabled();
void SetApproximateLastSeenEnabled(bool enabled);

void OnStatusUpdated(
	not_null<UserData*> user,
	Data::LastseenStatus was,
	Data::LastseenStatus now);

[[nodiscard]] std::optional<QString> OnlineText(
	not_null<UserData*> user,
	TimeId now);

[[nodiscard]] std::optional<QString> OnlineTextFull(
	not_null<UserData*> user,
	TimeId now);

[[nodiscard]] std::optional<crl::time> OnlineChangeTimeout(
	not_null<UserData*> user,
	TimeId now);

} // namespace Mod::LastSeen
