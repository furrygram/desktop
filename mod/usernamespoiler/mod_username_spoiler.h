/*
This file is part of a custom tdesktop modification.
It is kept outside the official Telegram source tree.
*/
#pragma once

#include "mod/usernamespoiler/mod_username_spoiler_logic.h"

#include "base/basic_types.h"
#include "rpl/rpl.h"
#include "ui/text/text_entity.h"

class PeerData;

namespace Settings::Builder {
class SectionBuilder;
} // namespace Settings::Builder

namespace Mod::UsernameSpoiler {

[[nodiscard]] Logic::Selection CurrentSelection();
[[nodiscard]] rpl::producer<Logic::Selection> SelectionValue();
void SetSelection(Logic::Selection selection);

[[nodiscard]] rpl::producer<TextWithEntities> DecorateUsernameValue(
	not_null<PeerData*> peer,
	rpl::producer<TextWithEntities> username);
[[nodiscard]] rpl::producer<TextWithEntities> DecorateSelectedUsernameValue(
	bool self,
	rpl::producer<TextWithEntities> username);
[[nodiscard]] TextWithEntities DecorateSelectedUsernameNow(
	bool self,
	TextWithEntities username);
[[nodiscard]] rpl::producer<TextWithEntities> DecorateUsernamesSubtextValue(
	not_null<PeerData*> peer,
	rpl::producer<TextWithEntities> subtext);

void AddSettings(Settings::Builder::SectionBuilder &builder);

} // namespace Mod::UsernameSpoiler
