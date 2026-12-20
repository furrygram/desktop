/*
This file is part of a custom tdesktop modification.
It is kept outside the official Telegram source tree.
*/
#pragma once

#include "ui/text/text_entity.h"

class QVariant;

namespace qthelp {
class RegularExpressionMatch;
} // namespace qthelp

namespace Window {
class SessionController;
} // namespace Window

namespace Mod::IdLookup {

void EnhanceTextEntities(TextWithEntities &text);
bool OpenByLocalUrl(
	Window::SessionController *controller,
	const qthelp::RegularExpressionMatch &match,
	const QVariant &context);

} // namespace Mod::IdLookup
