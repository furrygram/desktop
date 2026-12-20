/*
This file is part of a custom tdesktop modification.
It is kept outside the official Telegram source tree.
*/
#include "mod/idlookup/mod_idlookup.h"

#include "mod/idlookup/mod_idlookup_logic.h"

#include <algorithm>
#include <string_view>
#include <vector>

namespace Mod::IdLookup {
namespace {

[[nodiscard]] bool BlocksIdLink(EntityType type) {
	switch (type) {
	case EntityType::Url:
	case EntityType::CustomUrl:
	case EntityType::Email:
	case EntityType::Hashtag:
	case EntityType::Cashtag:
	case EntityType::Mention:
	case EntityType::MentionName:
	case EntityType::CustomEmoji:
	case EntityType::BotCommand:
	case EntityType::MediaTimestamp:
	case EntityType::BankCard:
	case EntityType::TonAddress:
	case EntityType::Code:
	case EntityType::Pre:
	case EntityType::FormattedDate:
		return true;
	default:
		return false;
	}
}

[[nodiscard]] bool Overlaps(
		const EntityInText &entity,
		int offset,
		int length) {
	const auto from = entity.offset();
	const auto till = from + entity.length();
	return from < offset + length && till > offset;
}

} // namespace

void EnhanceTextEntities(TextWithEntities &text) {
	if (text.text.isEmpty()) {
		return;
	}
	const auto view = std::u16string_view(
		reinterpret_cast<const char16_t*>(text.text.utf16()),
		text.text.size());
	const auto spans = Logic::FindUserIdSpans(view);
	if (spans.empty()) {
		return;
	}

	auto accepted = std::vector<Logic::IdSpan>();
	for (const auto &span : spans) {
		auto blocked = false;
		for (const auto &entity : text.entities) {
			if (!Overlaps(entity, span.offset, span.length)) {
				continue;
			}
			if (entity.type() == EntityType::Phone) {
				if (entity.offset() == span.offset
					&& entity.length() == span.length) {
					continue;
				}
				blocked = true;
				break;
			} else if (BlocksIdLink(entity.type())) {
				blocked = true;
				break;
			}
		}
		if (!blocked) {
			accepted.push_back(span);
		}
	}
	if (accepted.empty()) {
		return;
	}

	auto entities = EntitiesInText();
	entities.reserve(text.entities.size() + accepted.size());
	for (const auto &entity : text.entities) {
		auto remove = false;
		if (entity.type() == EntityType::Phone) {
			for (const auto &span : accepted) {
				if (entity.offset() == span.offset
					&& entity.length() == span.length) {
					remove = true;
					break;
				}
			}
		}
		if (!remove) {
			entities.push_back(entity);
		}
	}
	for (const auto &span : accepted) {
		const auto data = u"internal:~vibegram~:user:"_q
			+ QString::number(span.id);
		entities.push_back(EntityInText(
			EntityType::CustomUrl,
			span.offset,
			span.length,
			data));
	}
	std::sort(
		entities.begin(),
		entities.end(),
		[](const EntityInText &a, const EntityInText &b) {
			return (a.offset() != b.offset())
				? (a.offset() < b.offset())
				: (a.length() < b.length());
		});
	text.entities = std::move(entities);
}

} // namespace Mod::IdLookup
