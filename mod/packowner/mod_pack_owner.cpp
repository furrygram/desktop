/*
This file is part of a custom tdesktop modification.
It is kept outside the official Telegram source tree.
*/
#include "mod/packowner/mod_pack_owner.h"

#include "mod/localization/mod_localization.h"
#include "mod/packowner/mod_pack_owner_logic.h"
#include "mod/profileid/mod_profile_id.h"
#include "mod/userlookup/mod_user_lookup.h"

#include "base/weak_ptr.h"
#include "chat_helpers/compose/compose_show.h"
#include "data/data_peer.h"
#include "data/data_user.h"
#include "main/main_session.h"
#include "ui/text/text_entity.h"
#include "ui/widgets/popup_menu.h"
#include "window/window_session_controller.h"

#include "styles/style_menu_icons.h"

namespace Mod::PackOwner {
namespace {

using Localization::String;

void CopyId(
		const std::shared_ptr<ChatHelpers::Show> &show,
		std::uint64_t id) {
	TextUtilities::SetClipboardText(TextForMimeData::Simple(
		QString::number(static_cast<qulonglong>(id))));
	show->showToast(Localization::Tr(String::IdCopiedToast));
}

void CopyIdSilent(std::uint64_t id) {
	TextUtilities::SetClipboardText(TextForMimeData::Simple(
		QString::number(static_cast<qulonglong>(id))));
}

void ShowOwnerProfile(
		Main::Session *session,
		const std::shared_ptr<ChatHelpers::Show> &show,
		not_null<UserData*> user) {
	if (const auto window = show->resolveWindow()) {
		window->showPeerInfo(user);
	} else if (const auto fallback = session->tryResolveWindow()) {
		fallback->showPeerInfo(user);
	}
}

} // namespace

void AddMenuActions(
		Ui::PopupMenu *menu,
		Main::Session *session,
		std::uint64_t packId,
		std::shared_ptr<ChatHelpers::Show> show) {
	if (!menu || !session || !show) {
		return;
	}
	const auto weak = base::make_weak(session);
	const auto ownerId = Logic::OwnerIdFromPackId(packId);
	if (ownerId != 0) {
		menu->addAction(
			Localization::Tr(String::PackOwner),
			[=] {
				const auto strong = weak.get();
				if (!strong) {
					return;
				}
				UserLookup::ResolveUserById(
					strong,
					ownerId,
					[=](UserLookup::LookupResult result,
						UserData *user) {
						const auto strongNow = weak.get();
						if (!strongNow) {
							return;
						}
						if (result == UserLookup::LookupResult::Found && user) {
							ShowOwnerProfile(strongNow, show, user);
						} else {
							CopyIdSilent(ownerId);
						}
					});
			},
			&st::menuIconProfile);
	}
	if (ProfileId::CurrentState().mode
		!= ProfileId::Logic::Mode::Hidden) {
		menu->addAction(
			Localization::Tr(String::CopyId),
			[=] { CopyId(show, packId); },
			&st::menuIconCopy);
	}
}

} // namespace Mod::PackOwner
