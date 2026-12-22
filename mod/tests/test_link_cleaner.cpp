#include "mod/linkcleaner/mod_link_cleaner_logic.h"

#include <cstdlib>
#include <iostream>

using Mod::LinkCleaner::Logic::Clean;

int main() {
	const auto check = [](const char *url, const char *expected) {
		if (Clean(url) != expected) {
			std::cerr << "Unexpected result for " << url << '\n';
			std::exit(1);
		}
	};
	check("https://example.com/p?utm_source=x&v=abc%2Fdef&fbclid=z#part",
		"https://example.com/p?v=abc%2Fdef#part");
	check("https://example.com/?UTM_SOURCE=a&gclid=b", "https://example.com/");
	check("https://example.com/?a=1&a=2&utm_medium=a&empty=", "https://example.com/?a=1&a=2&empty=");
	check("https://example.com/p?utm_source=x#top", "https://example.com/p#top");
	check("https://example.com/?v=abc&si=42&ref=person", "https://example.com/?v=abc&si=42&ref=person");
	check("https://example.com/?utm_source=x&X-Amz-Signature=y", "https://example.com/?utm_source=x&X-Amz-Signature=y");
	check("https://example.com/?utm_source=x&token=secret", "https://example.com/?utm_source=x&token=secret");
	check("https://example.com/#?utm_source=x", "https://example.com/#?utm_source=x");
	check("tg://resolve?utm_source=x", "tg://resolve?utm_source=x");
	check("https://example.com/?q=a%26b&utm_campaign=x", "https://example.com/?q=a%26b");
	check("https://example.com/?utm_source=x&%73ig=y", "https://example.com/?utm_source=x&%73ig=y");
	check("https://example.com/?utm_source=x;id=2", "https://example.com/?utm_source=x;id=2");
}
