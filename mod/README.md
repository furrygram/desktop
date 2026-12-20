# Custom tdesktop modules

Custom functionality lives in this directory, outside `Telegram/SourceFiles`.
Official files only contain thin calls into a module; feature logic, policy
constants and tests stay here.

## Layout

- `accounts/` - connected-accounts limit removal.
- `vibegram/` - VibeGram Settings page and SVG logo.
- `lastseen/` - RAM-only approximate last seen for hidden statuses
  (`mod_lastseen_logic` is pure C++, `mod_lastseen` is the Qt/tdesktop adapter).
- `tests/` - standalone module tests.
- `CMakeLists.txt` — builds the modules, links them into `Telegram` and
  registers the tests.

`CMakeLists.txt` in the repository root adds this directory after
`Telegram` via one line: `add_subdirectory(mod)`.

## Accounts module

The module removes the connected-accounts limit and its Telegram Premium
dependence. `Mod::Accounts::EffectiveLimit(premiumAccounts)` returns
`INT_MAX - 2` regardless of the Premium account count. The subtraction keeps
official UI arithmetic (`limit + 1`, pinned-interval end) inside `int`; it is
an arithmetic guard, not a product limit. Adding accounts is governed only by
`Mod::Accounts::CanAdd()`, which does not inspect Premium status.

Official integration points:

- `Main::Domain::add()` and `Main::Domain::maxAccounts()` in
  `Telegram/SourceFiles/main/main_domain.cpp`.
- Connected-accounts info loading in
  `Telegram/SourceFiles/storage/storage_domain.cpp`: stored account count and
  index validation go through `ValidStoredCount()` and `ValidStoredIndex()`,
  so accounts with indices above 5 are restored after restart.
- The add-account button in
  `Telegram/SourceFiles/settings/sections/settings_information.cpp`.
- The Premium "Connected Accounts" upsell row in
  `Telegram/SourceFiles/boxes/premium_preview_box.cpp`: it is hidden while
  `ShowPremiumAccountLimit()` returns false.
- TGW storage cleanup in `Telegram/SourceFiles/tgw/tgw_storage.cpp`: instead
  of enumerating official indices 0..5, it scans account storage folders under
  `tdata` and removes every `tgw` cache folder.

The upstream constants in `main_domain.h` are left intact for untouched
Premium UI code, but they no longer control adding, switching, restoring or
cleaning up accounts in this fork. The usual unlimited-account paths that used
`Domain::maxAccounts()` comparisons (main menu, logout box, Premium limit
box trigger, account-list lock) use the module result automatically.

## VibeGram Settings module

`vibegram/mod_vibegram.{h,cpp}` adds the `VibeGram Settings` entry to the main
settings menu and its own settings section:

- official Telegram vector logo `https://telegram.org/img/t_logo.svg`
  (stored as `vibegram/logo.svg`, embedded through `vibegram/mod_vibegram.qrc`),
  rendered with `QSvgRenderer` at the device-pixel size with antialiasing and
  clipped to a circle; version title and short description;
- `Categories` section with a placeholder row (`No categories yet`, `soon`);
- `Links` section with placeholder rows for Channel, Chats, Translate and
  Documentation; clicks show a toast until real links are configured.

The source and qrc are compiled as part of the `Telegram` target from
`mod/CMakeLists.txt`. Upstream hooks are thin:

- `settings/sections/settings_main.cpp`: `Mod::VibeGram::AddSettingsMenuEntry(builder)`
  is called at the start of `BuildSectionButtons`;
- `info/settings/info_settings_widget.cpp`: `Mod::VibeGram::IsOwnSettingsSection(_type)`
  is added to the top-shadow exception list, and the section returns an empty
  `title()`, so the page has no header text or separator line (like AyuGram).

## Approximate last seen module

`lastseen/mod_lastseen.{h,cpp}` keeps a small RAM-only tracker per session for
users whose exact last seen is hidden from this account. It is intentionally
not persisted: after a restart only statuses observed online -> offline in the
new process have an approximation, and unknown hidden users keep the official
"last seen recently / within a week / within a month" text.

The feature is controlled by the `Approximate last seen` toggle, the first
function row in the `Categories` section of VibeGram Settings. It is off by
default and stored in `tdata/vibegram_lastseen_enabled` inside the working
directory. The toggle controls only display: status observation and RAM
recording keep running while it is off, so enabling it immediately shows the
time for already observed hidden users. On enabling/disabling, the module emits
`OnlineStatus` peer updates for recorded users so open chat headers/profiles
refresh at once.

How it works:

- `UserData::updateLastseen()` reports every status transition to the module
  (`Mod::LastSeen::OnStatusUpdated`). Only non-bot, non-service, non-self users
  are tracked. While a user is online, the tracker remembers when they were last
  observed online (including tdesktop's 30-second local pseudo-online after
  recent activity). When a hidden status goes offline, it records that moment.
- `Data::OnlineText()` and `Data::OnlineTextFull()` ask the module first through
  `Mod::LastSeen::OnlineText()` / `OnlineTextFull()`. The module answers only
  when the current `LastseenStatus` is hidden and offline and a RAM record
  exists. Exact visible last seen timestamps are returned unchanged (official
  wording without `~`), and online users still show "online". If the account
  hides its own last seen without Premium, the server hides every peer's exact
  time, so the same rule naturally applies to all observed peers.
- Chat headers use the official relative wording with `~` inserted before
  the number/time/date, e.g. `last seen ~57 minutes ago` /
  `был(а) ~57 минут назад`. The profile full-text path uses
  `last seen today at ~12:14` / `был(а) сегодня в ~12:14` (and `~` before
  date/time for older records). No new localization keys are added.
- `Data::OnlineChangeTimeout()` asks `Mod::LastSeen::OnlineChangeTimeout()` so
  the header refresh timer ticks at the next minute/hour boundary or local
  midnight while an approximate time is displayed.
- The pure tracker and timeout rules live in
  `lastseen/mod_lastseen_logic.{h,cpp}` and are tested without Qt in
  `tests/test_lastseen.cpp`.

Official hooks are thin:

- `data/data_user.cpp`: include module header; call
  `Mod::LastSeen::OnStatusUpdated(this, _lastseen, value);` in
  `UserData::updateLastseen()` before assigning `_lastseen`.
- `data/data_peer_values.cpp`: include module header; try the module in
  `OnlineChangeTimeout(user, now)`, `OnlineText(user, now)` and
  `OnlineTextFull(user, now)` before falling back to official formatting.

## Tests

The module tests are standalone and only require a C++20 compiler (keep the
build output outside the source tree):

```powershell
cmake -S mod -B D:\VibeGram\desktop\mod-test-out -G "Visual Studio 17 2022" -A x64
cmake --build D:\VibeGram\desktop\mod-test-out --config Debug
ctest --test-dir D:\VibeGram\desktop\mod-test-out -C Debug --output-on-failure
```

`mod_accounts` covers independence from the Premium count, adding past the old
3/6 limits, stored counts and indices above 5, and hiding the Premium
account-limit row. `mod_lastseen` covers online->hidden-offline recording,
hidden status variants keeping the recorded time, exact visible statuses
clearing it, local pseudo-online activity/expiry, new online cycles, unknown
users falling back, the list of recorded users for refresh, and the
next-change timeout boundaries. They do not replace
an application-level smoke test with real accounts.

## Updating upstream

Keep upstream release tags as merge sources and keep feature code in `mod/`.
After merging a new upstream tag, resolve conflicts at the thin call sites in
the files listed above, rebuild, and rerun the module tests plus an account
smoke test (add at least a fourth account, restart, switch between accounts).
