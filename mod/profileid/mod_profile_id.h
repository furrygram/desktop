/*
This file is part of a custom tdesktop modification.
It is kept outside the official Telegram source tree.
*/
#pragma once

#include "mod/profileid/mod_profile_id_logic.h"

#include "base/basic_types.h"
#include "rpl/rpl.h"
#include "ui/text/text_entity.h"

class PeerData;
class QString;

namespace Settings::Builder {
class SectionBuilder;
} // namespace Settings::Builder

namespace Mod::ProfileId {

[[nodiscard]] Logic::State CurrentState();
[[nodiscard]] rpl::producer<Logic::State> StateValue();
void SetState(Logic::State state);

[[nodiscard]] rpl::producer<TextWithEntities> ValueForPeer(
	not_null<PeerData*> peer);
[[nodiscard]] QString BotApiIdForPeer(not_null<PeerData*> peer);
[[nodiscard]] QString CopyIdText();
[[nodiscard]] QString BotCopyLabel();
[[nodiscard]] QString BotCopiedToast();
[[nodiscard]] QString SettingsControlId();
[[nodiscard]] bool LegacyBelowAboutEnabled();

void AddSettings(Settings::Builder::SectionBuilder &builder);

} // namespace Mod::ProfileId
