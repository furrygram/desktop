/*
This file is part of a custom tdesktop modification.
It is kept outside the official Telegram source tree.
*/
#include "mod/packowner/mod_pack_owner_logic.h"

#include <cstdint>
#include <iostream>

namespace {

using Mod::PackOwner::Logic::OwnerIdFromPackId;

int Failures = 0;

void Expect(std::uint64_t actual, std::uint64_t expected, const char *message) {
	if (actual != expected) {
		std::cerr << "FAIL: " << message
			<< " (expected " << expected << ", got " << actual << ")\n";
		++Failures;
	}
}

constexpr auto Pack(std::uint64_t high, std::uint64_t low = 0) {
	return (high << 32) | low;
}

} // namespace

int main() {
	Expect(OwnerIdFromPackId(0), 0, "zero pack");
	Expect(OwnerIdFromPackId(Pack(42)), 42, "plain owner id");
	Expect(OwnerIdFromPackId(Pack(0x80000001ULL)), 0x80000001ULL,
		"high bit owner id");
	Expect(OwnerIdFromPackId(Pack(42, 1ULL << 24)),
		42 + 0x100000000ULL, "extra high bit");
	Expect(OwnerIdFromPackId(Pack(42, 0x3fULL << 16)),
		42 | 0x80000000ULL, "sign bit marker");
	Expect(OwnerIdFromPackId(Pack(42, (0x3fULL << 16) | (1ULL << 24))),
		((42 | 0x80000000ULL) + 0x100000000ULL),
		"sign bit marker and extra high bit");
	Expect(OwnerIdFromPackId(Pack(42, 0x3eULL << 16)), 42,
		"wrong marker byte is ignored");
	Expect(OwnerIdFromPackId(Pack(42, 0xfeULL << 16)), 42,
		"only exact 0x3f marker is used");
	Expect(OwnerIdFromPackId(Pack(0x12345678ULL,
			(0x3fULL << 16) | (0x9aULL << 24))),
		((0x12345678ULL | 0x80000000ULL) + 0x100000000ULL),
		"mixed bits");

	if (Failures) {
		std::cerr << Failures << " failure(s)\n";
		return 1;
	}
	std::cout << "packowner logic tests passed\n";
	return 0;
}
