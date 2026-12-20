# Custom tdesktop modules

Custom functionality lives in this directory, outside `Telegram/SourceFiles`.
Official files only contain thin calls into a module; feature logic, policy
constants and tests stay here.

## Layout

- `accounts/` — connected-accounts limit removal.
- `tests/` — standalone module tests.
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

For layout testing with many accounts, `accounts/mod_accounts_preview.{h,cpp}`
adds demo rows to the real account list when the environment variable
`VIBEGRAM_PREVIEW_ACCOUNTS` is set (1..500), see
`D:\VibeGram\desktop\scripts\run_preview_accounts.cmd [count]`. It is a UI-only
preview and does not read or modify `tdata`. Thin hook:
`settings/sections/settings_information.cpp` calls
`Mod::Accounts::AppendPreviewAccounts(inner)` in `AccountsList::rebuild()`.

The source and qrc are compiled as part of the `Telegram` target from
`mod/CMakeLists.txt`. Upstream hooks are thin:

- `settings/sections/settings_main.cpp`: `Mod::VibeGram::AddSettingsMenuEntry(builder)`
  is called at the start of `BuildSectionButtons`;
- `info/settings/info_settings_widget.cpp`: `Mod::VibeGram::IsOwnSettingsSection(_type)`
  is added to the top-shadow exception list, and the section returns an empty
  `title()`, so the page has no header text or separator line (like AyuGram).

## Tests

The module tests are standalone and only require a C++20 compiler:

```powershell
cmake -S mod -B out/mod-test -G "Visual Studio 17 2022" -A x64
cmake --build out/mod-test --config Debug
ctest --test-dir out/mod-test -C Debug --output-on-failure
```

The tests cover independence from the Premium count, adding past the old 3/6
limits, stored counts and indices above 5, and hiding the Premium account-limit
row. They do not replace an application-level smoke test with real accounts.

## Updating upstream

Keep upstream release tags as merge sources and keep feature code in `mod/`.
After merging a new upstream tag, resolve conflicts at the thin call sites in
the files listed above, rebuild, and rerun the module tests plus an account
smoke test (add at least a fourth account, restart, switch between accounts).
