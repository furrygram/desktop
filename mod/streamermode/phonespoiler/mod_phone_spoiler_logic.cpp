/*
This file is part of a custom tdesktop modification.
It is kept outside the official Telegram source tree.
*/
#include "mod/streamermode/phonespoiler/mod_phone_spoiler_logic.h"

namespace Mod::PhoneSpoiler::Logic {

bool Any(Selection selection) {
	return selection.myNumber
		|| selection.otherNumbers
		|| selection.sharedContacts;
}

int Count(Selection selection) {
	return int(selection.myNumber)
		+ int(selection.otherNumbers)
		+ int(selection.sharedContacts);
}

bool Selected(Selection selection, Category category) {
	switch (category) {
	case Category::MyNumber: return selection.myNumber;
	case Category::OtherNumbers: return selection.otherNumbers;
	case Category::SharedContacts: return selection.sharedContacts;
	}
	return false;
}

Selection With(Selection selection, Category category, bool value) {
	switch (category) {
	case Category::MyNumber: selection.myNumber = value; break;
	case Category::OtherNumbers: selection.otherNumbers = value; break;
	case Category::SharedContacts: selection.sharedContacts = value; break;
	}
	return selection;
}

Selection None() {
	return {};
}

Selection All() {
	return { .myNumber = true, .otherNumbers = true, .sharedContacts = true };
}

Selection ToggleMaster(Selection selection) {
	return Any(selection) ? None() : All();
}

} // namespace Mod::PhoneSpoiler::Logic
