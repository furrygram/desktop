/*
This file is part of a custom tdesktop modification.
It is kept outside the official Telegram source tree.
*/
#include "mod/ads/mod_ads.h"

#include "mod/storage/mod_storage_qt.h"

namespace Mod::Ads {
namespace {

struct State {
	bool loaded = false;
	bool hidden = true;
};

[[nodiscard]] State &StateRef() {
	static auto result = State();
	return result;
}

} // namespace

bool Hidden() {
	auto &state = StateRef();
	if (!state.loaded) {
		state.hidden = Mod::Storage::ConfigBool(
			u"ads.hidden"_q,
			true);
		state.loaded = true;
	}
	return state.hidden;
}

void SetHidden(bool hidden) {
	auto &state = StateRef();
	state.loaded = true;
	state.hidden = hidden;
	Mod::Storage::ConfigSet(u"ads.hidden"_q, hidden);
}

} // namespace Mod::Ads
