/*
This file is part of a custom tdesktop modification.
It is kept outside the official Telegram source tree.
*/
#pragma once

#include "ui/text/text_entity.h"

#include "base/basic_types.h"

#include <cstdint>

class QVariant;
class UserData;

namespace Main {
class Session;
} // namespace Main

namespace qthelp {
class RegularExpressionMatch;
} // namespace qthelp

namespace Window {
class SessionController;
} // namespace Window

namespace Mod::IdLookup {

enum class LookupResult {
	Found,
	NotFound,
	Failed,
};

void EnhanceTextEntities(TextWithEntities &text);
void ResolveUserById(
	Main::Session *session,
	std::uint64_t id,
	Fn<void(LookupResult, UserData *, QString)> done);
bool OpenByLocalUrl(
	Window::SessionController *controller,
	const qthelp::RegularExpressionMatch &match,
	const QVariant &context);

} // namespace Mod::IdLookup
