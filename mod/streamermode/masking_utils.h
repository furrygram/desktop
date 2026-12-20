/*
This file is part of a custom tdesktop modification.
It is kept outside the official Telegram source tree.
*/
#pragma once

#include "ui/text/text_entity.h"

namespace Mod::StreamerMode::MaskingUtils {

[[nodiscard]] inline bool HasSpoiler(const TextWithEntities &text) {
	for (const auto &entity : text.entities) {
		if (entity.type() == EntityType::Spoiler) {
			return true;
		}
	}
	return false;
}

} // namespace Mod::StreamerMode::MaskingUtils
