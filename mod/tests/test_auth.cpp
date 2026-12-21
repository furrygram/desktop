/*
This file is part of a custom tdesktop modification.
It is kept outside the official Telegram source tree.
*/
#include "mod/auth/mod_auth_logic.h"

#include <iostream>

namespace {

using Mod::Auth::Logic::AuthEndpoint;
using Mod::Auth::Logic::Expired;
using Mod::Auth::Logic::ExtractInitData;
using Mod::Auth::Logic::MiniAppUrl;
using Mod::Auth::Logic::ResolvedUserMatches;

int Failures = 0;

void Expect(bool condition, const char *message) {
	if (!condition) {
		std::cerr << "FAIL: " << message << '\n';
		++Failures;
	}
}

} // namespace

int main() {
	Expect(
		AuthEndpoint("https://vibegram.tsf.sh/api/v1")
			== "https://vibegram.tsf.sh/api/v1/auth/",
		"auth endpoint");
	Expect(
		AuthEndpoint("https://vibegram.tsf.sh/api/v1/")
			== "https://vibegram.tsf.sh/api/v1/auth/",
		"auth endpoint trailing slash");
	Expect(
		MiniAppUrl("https://vibegram.tsf.sh/api/v1")
			== "https://vibegram.tsf.sh/api/v1/auth/miniapp",
		"mini app url");
	Expect(
		ExtractInitData(
			"https://example.com/#tgWebAppData=query_id%3D1%26user%3D%7B%22id%22%3A42%7D%26hash%3Dabc&tgWebAppVersion=8"
		) == "query_id=1&user={\"id\":42}&hash=abc",
		"extract encoded init data");
	Expect(
		ExtractInitData(
			"https://example.com/?tgWebAppData=a%3Db&x=1#frag"
		) == "a=b",
		"extract query init data");
	Expect(ExtractInitData("https://example.com/").empty(), "missing init data");
	Expect(Expired(1000, 941), "expired within skew");
	Expect(!Expired(1000, 900), "not expired");
	Expect(ResolvedUserMatches(42, 42), "matching id");
	Expect(!ResolvedUserMatches(42, 43), "mismatched id");
	Expect(!ResolvedUserMatches(0, 0), "zero id");
	Expect(Mod::Auth::Logic::kMaxFailures == 5, "max auth failures");
	Expect(Mod::Auth::Logic::RetryDelayMs(0) == 0, "no delay for zero");
	Expect(Mod::Auth::Logic::RetryDelayMs(1) == 3000, "first retry 3s");
	Expect(Mod::Auth::Logic::RetryDelayMs(2) == 5000, "second retry 5s");
	Expect(Mod::Auth::Logic::RetryDelayMs(3) == 10000, "third retry 10s");
	Expect(Mod::Auth::Logic::RetryDelayMs(4) == 30000, "fourth retry 30s");
	Expect(Mod::Auth::Logic::RetryDelayMs(5) == 0, "stop after 5 failures");
	Expect(Mod::Auth::Logic::RetryDelayMs(6) == 0, "no retry beyond cap");

	if (Failures) {
		std::cerr << Failures << " failure(s)\n";
		return 1;
	}
	std::cout << "auth logic tests passed\n";
	return 0;
}
