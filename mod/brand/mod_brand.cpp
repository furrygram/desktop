/*
This file is part of a custom tdesktop modification.
It is kept outside the official Telegram source tree.
*/
#include "mod/brand/mod_brand.h"

#ifdef Q_OS_WIN
#include "platform/win/windows_app_user_model_id.h"
#endif // Q_OS_WIN

namespace Mod::Brand {

void EnsureAppShortcut() {
#ifdef Q_OS_WIN
	Platform::AppUserModelId::ValidateShortcut();
#endif // Q_OS_WIN
}

} // namespace Mod::Brand
