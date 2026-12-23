# Custom tdesktop modules

Custom functionality lives in this directory, outside `Telegram/SourceFiles`.
Official files only contain thin calls into a module; feature logic, policy
constants and tests stay here.

## Project docs

- `ORIGINAL_CHANGES.md` - audit log of official-file hooks.
- `DEV_WORKFLOW.md` - local dev/release command reference.
- `BUILD_STATUS.md` - current known-good build/artifact state and verification notes.
- `PLAN.md` - roadmap and research plan.
- `research/` - research notes (Linux headless client, passcode/tdata audit, PoC).
- `AGENTS.md` - copy of the workspace rules for AI agents.

## Layout

- `accounts/` - connected-accounts limit removal.
- `vibegram/` - VibeGram Settings page and SVG logo.
- `lastseen/` - RAM-only approximate last seen for hidden statuses
  (`mod_lastseen_logic` is pure C++, `mod_lastseen` is the Qt/tdesktop adapter).
- `streamermode/` - Streamer Mode module: optional Windows-only capture
  hiding toggle (off by default; state in `tdata/vibegram_streamer_capture`)
  excluding visible top-level Telegram windows from screen capture, plus the
  masking submodules nested inside it:
  - `streamermode/phonespoiler/` - TG-spoiler hiding of own/other/shared-contact
    phone numbers (`mod_phone_spoiler_logic` is pure C++, `mod_phone_spoiler`
    and `mod_phone_spoiler_settings` are the Qt/tdesktop adapter and toggle
    widget);
  - `streamermode/usernamespoiler/` - TG-spoiler hiding of own/other usernames
    in profiles, settings and menus (`mod_username_spoiler_logic` is pure C++,
    `mod_username_spoiler` and `mod_username_spoiler_settings` are the
    Qt/tdesktop adapter and toggle widget).
- `ttlmedia/` - always-on viewing of self-destructing photos, videos, video
  messages (circles) and voice messages, plus the localized Burn/«Сжечь»
  context-menu action (`mod_ttlmedia_logic` is pure C++, `mod_ttlmedia` is
  the Qt/tdesktop adapter; strings come from the shared localization module).
- `updates/` - always-on blocking of the official Telegram Desktop updater:
  `Mod::Updates::Disabled()` returns true, so update UI is never shown and
  the client never downloads or installs an official update.
- `ads/` - switchable ad hiding (`Mod::Ads::Hidden()` reads `ads.hidden`,
  default on, `Скрывать рекламу` toggle in VibeGram Settings -> Not Sorted):
  blocks sponsored messages in channels and bot top bars, sponsored channel
  search results, the top-promoted / proxy sponsor channel and sponsored ads
  in the News feed. Matching Android `Hide ads` toggle and default.
- `buttoncopy/` - button context-menu actions: copy button name for every
  button, copy callback data for callback buttons, copy link for URL/WebApp
  buttons; rich callback buttons get a standalone two-item menu
  (`mod_button_copy_logic` is pure C++, `mod_button_copy` is the Qt adapter).
- `profileid/` - profile ID row in user/bot/channel/group profiles with a
  VibeGram Settings selector (Hide / Telegram API / Bot API), spoiler
  checkbox and join-date calendar button for chats/channels
  (`mod_profile_id_logic` is pure C++, `mod_profile_id` and
  `mod_profile_id_settings` are the Qt adapter and UI).
- `messagedetails/` - localized message info item at the bottom of the
  message context menu and a details box with message IDs, sender, dates,
  forwarding, flags, media metadata and text stats
  (`mod_message_details_logic` is pure C++, `mod_message_details` is the
  Qt/tdesktop adapter; strings come from the shared localization module).
- `idlookup/` - clickable numeric Telegram IDs in messages and media captions
  with a single-item preview popup (`mod_idlookup_logic` is the pure digit
  scanner, `mod_idlookup_text` does entity enrichment, `mod_idlookup` is the
  preview UI; details below).
- `userlookup/` - shared user resolver (local cache -> VibeGram API ->
  `ResolveUsername` + peer-ID check) used by `idlookup` and `packowner`
  (`mod_user_lookup_logic` is pure C++ for URL/matching helpers,
  `mod_user_lookup` is the Qt/network adapter).
- `packowner/` - sticker/emoji pack context-menu Owner and Copy ID actions
  (`mod_pack_owner_logic` is pure C++, `mod_pack_owner` is the Qt adapter).
- `localization/` - shared ru/en string table (`Mod::Localization::Tr`):
  Russian for any `ru`/`ru-*`/`ru_*` language id, English for every other
  language. All user-facing module strings live in
  `localization/mod_localization_strings.cpp`.
- `storage/` - central SQLite database `tdata/vibegram.db` (`Mod::Storage`):
  the `config` KV table for all custom module settings, `auth_tokens` for
  per-account DPAPI-encrypted tokens, and the message-history tables
  (`deleted_messages`, `message_revisions`, `media_files`). On first start
  legacy `tdata/vibedata.db`, module INI/flag files, `tdata/auth/*` and
  `tdata/vibedata_files` are imported and removed. SQLite is linked through
  the bundled `Libraries/win64/tde2e/sqlite` amalgamation (`mod_sqlite`).
- `msghistory/` - persistent deleted/edited message history. Storage is the
  SQLite database `tdata/vibegram.db` (`deleted_messages`, `message_revisions`,
  and the `media_files` mapping `relative_path -> blob_hash, size`); legacy
  `tdata/vibedata.db` logs and old in-DB BLOB data are imported and removed.
  Captioned media/files live as content-addressed files in `deleted_blobs`
  next to the executable (filename = SHA-256 of the bytes, deduplicated);
  missing blob files remove their mapping and broken media record/reference
  from the DB automatically. Pending downloads are staged in
  `tdata/vibegram_media_pending` and imported before the temporary file is
  deleted. Settings live in the `config` table under `message_history.*` keys (legacy
  `vibegram_msghistory.ini` is migrated): Save Deleted
  Messages, Save Edits History, Save in Bot Dialogs, Replace with Icons,
  Deleted Mark / Edited Mark (editable with reset), Translucent Deleted
  Messages. Saving toggles only gate new records; previously saved records
  remain and appear again after re-enabling. Deleted messages are kept inline
  when saving is enabled; the edit history lists only saved previous versions
  (the current version already shown in chat is not appended), while the
  deleted screen opens from the chat three-dot menu. The history/deleted
  section and message items are ported from AyuGram (`history_section`,
  `history_inner`, `history_item`) and use Telegram's normal message rendering.
  In edit history the context menu follows AyuGram's simplified message menu
  (Copy text for a regular message, media/link actions where applicable);
  deleted messages keep reply/copy actions and the AyuGram
  "Обычная пересылка запрещена." restriction block in the chat/saved deletion
  view. Local media edits snapshot the previous version and the server echo
  skips duplicate saving. Icons use AyuGram's clipboard, pencil and trash-bin
  PNGs compiled into `mod_msg_history_icons.cpp`; message menu History action
  sits after Copy before Forward/Delete per AyuGram. `mod_msg_history_logic`
  is pure C++, `mod_msg_history_store` handles SQLite persistence and the
  in-memory UI mirror, `mod_msg_history_storage` holds the SQL queries,
  `history_section` / `history_inner` / `history_item` the section, and
  `mod_msg_history` the Qt/tdesktop adapter.
- `msghistorycleanup/` - separate cleanup module for saved message history.
  It only reads/plans against `Mod::MessageHistory::Store`; the store
  applies batches of up to 32 operations in atomic SQLite transactions,
  yielding between batches on the GUI event loop. There is no synchronous
  VACUUM: freed database pages are reusable and excluded from occupied
  history storage. Media references are checked against both history tables
  again at deletion time, and shared blobs are preserved until their last
  mapping is removed. File ownership stays in `msghistory/`. The VibeGram Settings -> Message
  History page shows the current usage and opens a Telegram-Android-style
  Storage Usage screen: donut chart with percentages, categories sorted by
  size with colored checkboxes (Photos, Videos, Video messages, Voice
  messages, Files, GIF, Stickers, Audio, Other), a blue Clear button that
  clears all categories by default, and a category page with the same
  chart, select-all checkbox and per-record/file checkboxes. `Clear` asks
  for confirmation and removes only selected records and unreferenced
  files; `mod_history_cleanup_logic` is pure C++, the adapter
  handles scanning/execution and `mod_history_cleanup_section.cpp` renders
  the section. Tests: `mod_historycleanup` (selection and shared paths),
  `mod_storage` (transaction rollback, 512 record batch cleanup, live
  references and shared blob hashes).
- `deletedsaver/` - per-category file filter for new deleted messages:
  `Личные чаты`, `Боты`, `Группы`, `Каналы` (each also has a separate toggle).
  File types: Photos, Videos, Voice messages (`Voice` + `VideoMessage`
  circles), GIF, Files, Audio, Stickers. Each category stores its own mode
  (`Всех` / `Никаких`) and two exception lists (`exclude` / `include`) scoped
  by account, mirroring Telegram Desktop privacy exceptions; switching the
  mode keeps both lists, saving one removes overlap from the other. Rules
  live in `config` key `message_history.deleted_file_saver_v1` as JSON
  (defaults preserve existing behavior: all enabled, all types, mode All,
  empty lists). `SnapshotItem` in `mod/msghistory` consults the module for
  new deleted messages only: a rejected file is not copied/downloaded into
  `deleted_blobs`, while the deleted message record itself stays. Existing
  saved files and edit-history revisions are unaffected. `mod_deleted_saver_logic`
  is pure C++ (rules, classifier, JSON), `mod_deleted_saver` is the
  storage/reactive adapter, `mod_deleted_saver_ui` renders the main rows,
  four detail sections (with «Добавить исключения» heading, «Никогда не
  сохранять» / «Всегда сохранять» actions), and privacy-style peer picker.
  Main Message History blocks are separated with `builder.addDivider()`.
  Category rows share one full-row hover across the separate toggle via a
  local `SeparatedToggleHover` filter. Tests:
  `mod_deletedsaver` and `mod_msghistory`.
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
- localized `Categories` section with two icon category rows (separate
  pages, like AyuGram): `Not Sorted` / `Без сортировки` opens a page with the
  `Approximate last seen` toggle (no leading icon) and the `Show dialog ID` /
  `Показывать ID диалога` selector (Hide / Telegram API / Bot API);
  `Streamer Mode` / `Режим стримера` opens a page with the
  `Hide windows from streams` / `Скрывать окна в стримах` toggle,
  then the common `Masking` / `Маскировка` heading and the toggles
  `Phone numbers` / `Номера телефонов`, `Usernames` / `Юзернеймы` and
  `Dialog ID` / `ID диалога`;
- localized `Links` section with placeholder rows for Channel, Chats,
  Translate and Documentation; clicks show a localized toast until real links
  are configured.

All visible labels and toasts are translated through the shared localization
module (Russian for Russian clients, English for every other language).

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
function row in the `Not Sorted` section of VibeGram Settings; the row uses
the no-icon settings style and has no leading clock icon. It is off by
default and stored in `tdata/vibegram.db` (`config` key `lastseen.enabled`;
legacy `tdata/vibegram_lastseen_enabled` is migrated). The toggle controls only display: status observation and RAM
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

## Phone spoiler module

`streamermode/phonespoiler/` hides phone numbers with Telegram's native text spoiler
(`EntityType::Spoiler`): the leading `+` stays visible, the digits and the rest
of the number are covered by the spoiler until clicked/revealed. The Shared
contacts category is an exception: it removes phone entries from shared-contact
cards/details instead of drawing a spoiler over them. The feature is configured
by a collapsible toggle group in VibeGram Settings with three independent
categories:

- **My phone number** - own number in the settings cover, Edit Profile row,
  own profile, phone validation suggestion, share/auth confirmations, etc.
  The official per-session `phoneNumberHidden` (context-menu spoiler) is also
  honored.
- **Other users' phone numbers** - other users' numbers in their profile,
  contact edit cover, short-info popup, etc., wherever Telegram actually
  displays their phone (contacts or publicly visible profile phone).
- **Shared contacts** - phone numbers are omitted from the shared-contact
  message card (and the name is vertically centered), while clicking the card
  still opens the contact details menu with each phone item covered by a
  TG-spoiler; drag text omits the phone while hidden. The card updates live on
  selection changes without reopening the chat. This category is deliberately
  independent from other users.

The header row shows the selected count (`Phone numbers  0/3`), the master
toggle selects all three categories when turned on and clears them when turned
off, and clicking the row expands/collapses the three checkbox rows. All
categories are off by default and persisted in `tdata/vibegram.db` (`config` keys `phone_spoiler.*`; legacy
`tdata/vibegram_phone_spoiler.ini` is migrated). Changing the selection updates open reactive widgets immediately.

Official hooks (thin, all delegate to `Mod::PhoneSpoiler`):

- `info/profile/info_profile_values.cpp`: `PhoneValue` is decorated through
  `Mod::PhoneSpoiler::DecoratePhoneValue`, and `PhoneWithSpoilerValue` delegates
  to the same module function (so profile, Edit Profile, URL-auth confirmation
  and settings phone row inherit the spoiler reactively).
- `settings/sections/settings_main.cpp`: settings `Cover` renders its phone
  through `DecoratePhoneNow` and refreshes on `SelfPhoneHiddenValue`; the
  "Is ... still your number?" suggestion title uses `DecoratePhoneTitle`.
- `boxes/peers/edit_contact_box.cpp`: contact edit `Cover` status calls
  `DecoratePhoneNow` for the other user.
- `boxes/peers/peer_short_info_box.cpp`: short-info phone row uses
  `DecorateSelectedPhoneValue(_type == Self, phoneValue())`.
- `history/view/media/history_view_contact.cpp` + `history_view_contact.h`:
  when `SharedContactPhonesHidden()` is true, `AddContactClickHandler` skips
  the phone drag text, the card's `_phoneLines` are ignored by
  `countOptimalSize()`/`draw()` (and the name line is vertically centered by
  `(inner.height() - lineHeight) / 2`), while `VcardBoxFactory` still opens
  the contact details menu for any non-empty vCard and renders phone rows via
  `label->setMarkedText(DecorateSharedContactPhone(tr::marked(Ui::FormatPhone(value))))`
  (FlatLabel supplies its own spoiler repaint context). When the category is
  off, the card layout/phone lines and the contact details menu remain the
  original plain rendering. `Contact` owns the `SelectionValue()` subscription
  in `_selectionLifetime` and calls `history()->owner().requestViewResize(_parent)`
  on shared-contacts visibility changes, so the card updates live without
  reopening the chat.
- `history/view/history_view_contact_status.cpp`: own-phone sharing confirmation
  uses `DecoratePhoneNow`.

The pure selection logic lives in
`streamermode/phonespoiler/mod_phone_spoiler_logic.{h,cpp}` and is tested without Qt in
`tests/test_phone_spoiler.cpp`.

## Username spoiler module

`streamermode/usernamespoiler/` hides `@username` mentions with the same native TG
spoiler while keeping the leading `@` visible; only the username text after
`@` is covered. It applies to profiles, settings and menus — not chat
messages. The collapsible VibeGram Settings group mirrors the phone toggle:

- **My username** - own username in the settings cover, VibeGram/Telegram
  settings Edit Profile row, own profile page, own short-info popup, username
  management list, own QR auth/link labels, etc.
- **Other users' usernames** - other users' usernames in their profile page,
  profile short-info popup, profile secondary usernames subtext, QR labels and
  similar non-chat info surfaces.

The header shows `Usernames  0/2`; the master toggle selects both
categories when turned on and clears them when turned off; clicking the row
expands/collapses the two checkbox rows. All categories are off by default and
persisted in `tdata/vibegram.db` (`config` keys `username_spoiler.*`; legacy
`tdata/vibegram_username_spoiler.ini` is migrated). Reactive values refresh open widgets immediately when the
selection changes.

Official hooks (thin, all delegate to `Mod::UsernameSpoiler`):

- `info/profile/info_profile_values.cpp`: `UsernameValue` wraps its producer
  through `DecorateUsernameValue(peer, value)`, covering profile rows, Edit
  Profile settings, settings cover, QR labels and other `UsernameValue`
  consumers without double-spoiling.
- `info/profile/info_profile_actions.cpp`: `UsernamesSubtext` wraps its
  result through `DecorateUsernamesSubtextValue(peer, result)` so secondary
  usernames shown under the profile username are covered too. Both
  `usernameLine.text` and `usernameLine.subtext` install their copy/link
  callback through
  `OverrideLinkClickHandlerPreservingSpoilers(label, callback)`, which lets
  an unrevealed `SpoilerClickHandler` click reveal the spoiler first and only
  forwards the next click to the original copy/open callback.
- `settings/sections/settings_main.cpp`: the settings cover username now
  passes `value` as `TextWithEntities` to `tr::link` (with
  `tr::marked` for the empty "add username" branch), preserving its spoiler
  entities instead of rebuilding from plain `value.text`. Its cover click
  handler is installed through the same spoiler-preserving helper, so the
  first click on the hidden username reveals it and the next click copies the
  link/opens usernames as before.
- `settings/sections/settings_information.cpp`: the Edit Profile username
  `AddRow` call passes `markedValue = true`, so the right label renders the
  marked spoiler text instead of converting to a plain string, and the
  right-click copy menu receives the username text.
- `boxes/peers/peer_short_info_box.cpp`: the short-info username row uses
  `DecorateSelectedUsernameValue(_type == PeerShortInfoType::Self, usernameValue())`.
- `boxes/peers/edit_peer_usernames_list.cpp`: `UsernamesList::Row` takes a
  `self` flag from `_peer->isSelf()` and fills its drawn title in the
  constructor body with
  `setMarkedText(_st.nameStyle, DecorateSelectedUsernameNow(...), kDefaultTextOptions, Ui::Text::MarkedContext{ .repaint = [this] { update(); } })`,
  supplying the repaint callback required by the standalone `Ui::Text::String`
  spoiler animation.

The pure selection logic lives in
`streamermode/usernamespoiler/mod_username_spoiler_logic.{h,cpp}` and is tested without Qt
in `tests/test_username_spoiler.cpp`.

## Updates module

`updates/` keeps VibeGram from being replaced by the official Telegram
Desktop build. `Mod::Updates::Disabled()` always returns `true`, and the
hook in `core/update_checker.cpp` makes `Core::UpdaterDisabled()` return
`true` regardless of the compile-time option. As a result:

- the left-column «Update Telegram» button in `dialogs/dialogs_widget.cpp`
  is never created (its `checkUpdateStatus` is guarded by
  `!Core::UpdaterDisabled()`);
- `UpdateChecker` is not started from the main widget, sandbox, settings or
  intro, and the Settings update section is hidden (`HasUpdate()` is false);
- `Core::Restart()` does not set the update-restart flag, and the launcher
  does not run the updater to install a downloaded package.

The build script additionally passes `-DDESKTOP_APP_DISABLE_AUTOUPDATE=ON`,
so the updater target is not built at all. No settings toggle exists.

## Button copy module

`buttoncopy/` adds copy actions when right-clicking message buttons:

- Regular inline keyboard buttons and buttons in rich messages (button rows
  and inline button entities) in the normal message context menu get
  **Копировать название / Copy name** for every recognised button.
- Callback and CallbackWithPassword buttons also get **Копировать callback /
  Copy callback** below the name action and copy the raw callback data.
- URL, Auth, WebView and SimpleWebView buttons also get **Копировать ссылку /
  Copy link** below the name action when payload data is present; WebApp
  buttons (`WebView`, `SimpleWebView`) expose their URL this way.
- Rich buttons with callback data use a standalone custom two-item menu
  (copy name, copy callback) instead of the full message menu.
- Rich CopyText buttons keep their stock copy action after the name action;
  buttons without copyable payload still get the name action.

Module strings come from the shared localization table: `ru` (including
ru-RU/ru_RU) uses Russian, `en` and every other language fall back to
English; the link label uses the standard `tr::lng_context_copy_link` key.

Official hooks (thin, all delegate to `Mod::ButtonCopy`):

- `iv/markdown/iv_markdown_button_row.cpp`: `RichPageButtonClickHandler`
  implements `Mod::ButtonCopy::Provider` and returns the live rich button row
  record via `FromButton(*lookup(), true)`.
- `iv/markdown/iv_markdown_article_text.cpp`: `InlineButtonClickHandler`
  implements `Provider` and parses its inline button entity data via
  `FromInlineButtonData`.
- `history/view/history_view_context_menu.cpp`: `AddCopyLinkAction` calls
  `AddContextActions` before the stock link copy; `AddPostLinkAction`
  suppresses the generic message/post link copy for recognised buttons.
- `history/history_inner_widget.cpp` and
  `history/view/history_view_list_widget.cpp`: show the custom rich callback
  menu before the normal menu; the HistoryInner menu also adds
  `AddContextActions` at the stock copy-link position and treats buttons like
  copyable links for the surrounding menu conditions.
- `mod/CMakeLists.txt` adds the include path to `td_iv` because the rich
  button handlers live in that static library.

Pure decision logic (language resolution, button kind predicates, action
ordering) lives in `buttoncopy/mod_button_copy_logic.{h,cpp}` and is tested
in `tests/test_button_copy.cpp`.

## Profile ID module

`profileid/` shows a profile's ID below the bio/description for users, bots,
channels, groups and other peers. The `Show dialog ID` / `Показывать ID диалога`
selector row in VibeGram Settings (inside `Not Sorted` / `Без сортировки`) is
a selector button with the current value on the right (Hide / Telegram API /
Bot API); clicking it opens a `SingleChoiceBox`. The separate `Dialog ID` /
`ID диалога` toggle row in `Streamer Mode` -> `Masking` enables ID masking:
when on and an ID mode is selected, the ID text is wrapped in
`EntityType::Spoiler` (first click reveals, next click copies). Settings are
stored in `tdata/vibegram.db` (`config` keys `profileid.display_mode`,
`profileid.spoiler`; legacy `tdata/vibegram_profile_id.ini` is migrated with
the old `enabled` key mapped to Telegram API mode); stale legacy keys are
removed with the old file on migration.

- `Hidden`: the ID block is empty and collapsed.
- `Telegram API`: single positive ID everywhere: users, basic groups and
  channels all display bare `peer->id.value & PeerId::kChatTypeMask`.
- `Bot API`: users keep the positive ID; basic groups get `-<id>`; channels and
  supergroups get `-(10^12 + channelId)` (visible `-100...`).

A single `ID` block shows the selected ID as code-styled clickable text;
clicking it copies that ID through the internal `~peer_id~:copy:` handler
with a localized toast. For chats/channels/groups (not users/bots) a calendar
icon button replaces the old bot-copy button beside the block. Clicking it
shows an `ImportantTooltip` with:

- subscription date from `ChannelData::inviteDate` for channels/supergroups
  when loaded and the user is not the creator;
- creation date (`ChannelData::date` / `ChatData::date`) as fallback,
  including basic groups and channels without a loaded invite date.

The date text is localized (Russian for Russian clients, English otherwise;
dates use the matching locale). Users and bots keep no calendar button.

The old upstream experimental option `Show Peer IDs in Profile`
(`Info::Profile::kOptionShowPeerIdBelowAbout`) remains as a navigation row in
Experimental Settings, but without a toggle: clicking the row opens the
`Not Sorted` category page with the `Show dialog ID` selector highlighted
(same pattern as AyuGram referrer rows). Its legacy below-about ID text and drag hook are
gated off through `Mod::ProfileId::LegacyBelowAboutEnabled()` (always false),
so it cannot duplicate the new block even if the old option was persisted.
`export/export_api_wrap.cpp` is unchanged (no module include path needed in
`td_export`).

The phone-number and username spoiler lists in the same settings page use the
same right-shifted checkbox padding (`settingsCheckboxPadding.left +
settingsCheckboxesSkip`) and no longer auto-expand when their toggle is
switched on.

Pure logic lives in `profileid/mod_profile_id_logic.{h,cpp}` and is tested in
`tests/test_profile_id.cpp`.

## Self-destructing media module

`ttlmedia/` lets the user view incoming self-destructing media without
notifying the server: opening TTL photos, videos, video messages (circles) and
voice messages does not call `markContentsRead` or send
`ReadMessageContents`, and closing/stopping the viewer does not locally clear
the still-unread item. The media remains self-destructing/unread and is not
converted into a saved normal message or persisted locally. To burn explicitly,
the context menu has the localized **Burn / Сжечь** action for incoming unread
TTL media, which sends `ReadMessageContents`, applies the affected state,
marks the item read locally and calls `clearMediaAsExpired()` so the media is
also burned/cleared locally in this client. The TTL voice/round viewer uses "Close" instead of
"Delete and close" and shows the infinite-playback note; the single-view
photo/video overlay tooltip shows the infinite-viewing note.

Saving/downloading menus for TTL media are enabled as in AyuGram:
`forbidsSaving()` no longer blocks TTL media, `ItemHasTtl` is disabled while
the module is enabled, and the overlay allows creating a sticker from TTL
photos/videos. TTL documents no longer get `setForbidsFileSave()` while the
module is enabled, so "Save as..." on an unopened TTL video downloads and saves
it. An unopened TTL photo is resolved from the message media when the link
carries no photo properties, so its context menu also offers "Save image" and
"Copy image"; both load the full image on demand first, like video save.
TTL media remains non-forwardable (`MediaPhoto` and `MediaFile`
`allowsForward()` are unchanged), so Forward is not offered.

Module strings come from the shared localization table: `ru` (including
ru-RU/ru_RU) uses Russian, `en` and every other language (including
Ukrainian) fall back to English. No custom keys are added to the official
language resources.

Official hooks (thin, all delegate to `Mod::TtlMedia`):

- `apiwrap.cpp`: both `markContentsRead` overloads early-skip incoming
  unread TTL media via `Mod::TtlMedia::SkipMarkContentsRead(item)` — neither
  local `markContentsRead(true)` nor the `ReadMessageContents` request is sent.
- `history/history_item.cpp`: `clearMediaAsExpired` returns early for incoming
  unread TTL media while the module is enabled, so closing the viewer/stopping
  playback does not locally clear the item; `forbidsSaving` allows TTL media
  when the module is enabled (still keeping `forbidsForward` and paid-media
  restrictions). Standard `ShowTtlMediaAsExpired`/`isTtlCoveredMedia`
  behavior is unchanged.
- `chat_helpers/ttl_media_layer_widget.cpp`: the incoming TTL viewer uses the
  standard Close label, localized infinite-playback notes for voice/round
  messages, and does not mask the round content while the item is unread.
- `media/view/media_view_overlay_widget.cpp`: the single-view TTL badge
  tooltip for incoming photos/videos uses the localized infinite-viewing note;
  the Create sticker action is allowed for TTL photos/videos while the module
  is enabled.
- `history/view/history_view_context_menu.cpp`: calls
  `Mod::TtlMedia::AddBurnAction` in `AddMessageActions`; `ItemHasTtl`
  returns false while the module is enabled, enabling Save sound/Save as for
  TTL voice/round messages without enabling Forward.
- `data/data_media_types.cpp`: skips `setForbidsFileSave()` for TTL
  `MediaFile` documents while the module is enabled, unblocking "Save as..."
  for unopened TTL videos.
- `history/history_inner_widget.cpp`: calls `AddBurnAction` from the chat
  right-click context menu; resolves TTL photo/document media from the message
  for the link context menu, and offers load-on-demand Save image/Copy image
  for TTL photos whose large size is not loaded yet.
- `history/view/history_view_context_menu.cpp`: alongside the Burn/Save-sound
  hooks above, photo Save image/Copy image go through
  `Mod::TtlMedia::SavePhotoWithDialog` / `CopyPhotoToClipboard` so unloaded
  TTL photos are fetched before saving/copying, and FillContextMenuItems
  resolves TTL photo/document media from the message.

The pure rules (language resolution, skip-mark-read and burn eligibility) live
in `ttlmedia/mod_ttlmedia_logic.{h,cpp}` and are tested in
`tests/test_ttlmedia.cpp`.

## Message details module

`messagedetails/mod_message_details.{h,cpp}` adds a localized "Информация о
сообщении" / "Message info" action with `st::menuIconInfo` at the very bottom
of the message context menu (single message only) and opens a
`Ui::GenericBox` with details grouped into sections:

- General: message ID, full ID (`peer:msg`), chat name/type and Telegram API /
  Bot API chat IDs, raw peer ID, sender and sender ID, author, via-bot, date,
  edit date, forwarded-from/original date/original ID, reply/topic,
  direction, message kind, flags (pinned, silent, scheduled, post, ephemeral,
  spoiler), views/replies, direct link, expiry date, media TTL and inline
  button count;
- Media: media kind, photo/document IDs, filename, MIME, dimensions, file
  size, duration, web-page title/URL and shared-contact name/phone;
- Content: text length, entity count and a truncated text preview.

Values are selectable and right-click copies the value; the "Скопировать всё"
/ "Copy all" button copies the full plain-text dump and shows a toast.
Module texts come from the shared localization table: Russian for Russian
clients and English for every other language (`mod_message_details_logic`
still handles language detection, byte/duration formatting and text
truncation).

Official integration points (thin hooks):

- `history/view/history_view_context_menu.cpp`: `FillContextMenuItems()`
  appends `Mod::MessageDetails::AddAction(...)` after
  `MaybeAddWhenEditedForwardedAction(...)` when `item` is set and no
  multi-selection is active.
- `history/history_inner_widget.cpp`: `HistoryInner::showContextMenu()`
  calls `Mod::MessageDetails::AddAction(...)` next to the existing TTL Burn
  action for the single-message case.

## Numeric ID lookup module

`idlookup/` makes bare numeric Telegram user IDs (5-11 digits, as in AyuGram)
clickable in message text and media captions. Pure scanner rules live in
`idlookup/mod_idlookup_logic.{h,cpp}` (tested in `tests/test_idlookup.cpp`),
entity enrichment lives in `idlookup/mod_idlookup_text.cpp`, and the popup
preview with the userpic cache lives in `idlookup/mod_idlookup.cpp`.

- `history/view/history_view_element.cpp`: `Element::validateText()` enriches
  the display copy with `Mod::IdLookup::EnhanceTextEntities(text)` before
  `setTextWithLinks(text)`.
- `history/view/media/history_view_media.cpp`: `Media::createCaption()`
  enriches the caption copy the same way.
- `core/local_url_handlers.cpp`: `InternalUrlHandlers()` maps
  `^user:([0-9]{1,11})$` to `Mod::IdLookup::OpenByLocalUrl`.

The scanner accepts 5-11 ASCII digits with word/mention boundaries, rejects
leading zero/zero and phone-like windows (11 digits starting with 7/8, leading
+, parentheses, or two or more hyphens with 10+ digits), and skips URL,
CustomUrl, email, hashtag, cashtag, mention, custom emoji, bot command,
timestamp, bank card, TON, code, pre and date entities. An exact overlapping
server `Phone` entity for a valid ID is replaced with a `CustomUrl` entity
`internal:~vibegram~:user:<id>`.

Clicking an ID opens a single-item popup preview (no copy/add-contact buttons):
`Загрузка...` / `Loading...` while resolving, then avatar + name +
`Показать профиль` (via official `tr::lng_context_view_profile`, opens the
profile) or `Профиль не найден` / `Profile not found` when no user matched or
`Не удалось загрузить профиль` / `Failed to load profile` on request errors.

Resolution uses the shared `Mod::UserLookup::ResolveUserById` described below.
Preview avatars are kept in a 64-entry LRU cache of `PeerUserpicView` so
userpics are not re-fetched between popup openings.

## User lookup module

`userlookup/` is the shared numeric user-ID resolver used by both `idlookup`
(ID preview) and `packowner` (pack owner menu).
`Mod::UserLookup::ResolveUserById(session, id, callback)` checks local cache
(`session.data().userLoaded(UserId)`), then `GET /api/v1/user/{id}` (5-second transfer timeout, same as Android; default
base `https://vibegram.tsf.sh/api/v1`, override with `API_BASE`),
then `contacts.ResolveUsername` with a strict peer-ID match. Requests carry
`Authorization: Bearer <token>` and `X-Device-Id`; on 401 the resolver asks
`Mod::Auth::InvalidateAndAcquire` for a fresh token and retries once. The
callback receives
`LookupResult::Found` with `UserData*`, `NotFound` for a missing username,
`USERNAME_*` error, mismatched peer or missing cached user, `Blocked` for
403 `user_blocked`, `Timeout` for an API timeout while authorized,
`AuthError` when token acquisition fails/times out, `RateLimited` for
429/`rate_limited`, or `Failed` for network/HTTP/API/other MTP errors. The API `registered` field is currently
ignored by the client. Pure helpers `ApiUserUrl` / `ResolvedUserMatches` live
in `userlookup/mod_user_lookup_logic.{h,cpp}` and are tested in
`tests/test_user_lookup.cpp`.

## Auth module

`auth/` obtains and stores VibeGram API tokens on desktop. `Main::Session`
calls `Mod::Auth::Start(this)`; the module resolves `@mmbasebot` via MTProto,
requests the Mini App WebView to obtain `tgWebAppData`, and POSTs
`{init_data, device_id}` to `POST /api/v1/auth/` (override base with
`API_BASE`). The opaque token TTL is 7 days with no refresh; HTTP timeout is
8 s total, each MTProto auth RPC has an explicit 8 s timeout and
`requestWebView` falls back to `requestSimpleWebView`; retries are 3 s, 5 s,
10 s, 30 s and stop after 5 consecutive failures (an explicit lookup resets the
cycle). Failed/timed-out waits map to the localized auth error. The VibeGram
Settings auth status label is reactive and updates with the session state.
`device_id` is stored in `tdata/vibegram.db` (`config` key
`auth.device_id`); encrypted token JSON blobs are stored in `auth_tokens`
keyed by account id (DPAPI on Windows). Legacy `tdata/auth/device_id` and
`tdata/auth/token_<uid>.bin` are migrated into the database on first use and
removed. The VibeGram Settings page shows the current auth status text.

## Sticker/emoji pack owner module

`packowner/` appends `Владелец` / `Pack Owner` and (when the VibeGram "Show
dialog ID" mode is not Hidden) `Копировать ID` / `Copy ID` to the three-dot
menu of sticker and emoji packs; masks are excluded like in AyuGram. Official
hook: `boxes/sticker_set_box.cpp` calls
`Mod::PackOwner::AddMenuActions(raw, _session, _inner->setId(), _show)` after
`fillSetCreatorFooter(raw)` for `Data::StickersType::Stickers` and
`Data::StickersType::Emoji`.

- The owner user ID is decoded from the pack ID with corrected
  `getUserIdFromPackId` bit rules (`Logic::OwnerIdFromPackId` in
  `packowner/mod_pack_owner_logic.{h,cpp}`, tested in
  `tests/test_pack_owner.cpp`). AyuGram's pack menu still used the naive
  `setId >> 32`; we use its corrected helper.
- `Владелец` / `Pack Owner` (`st::menuIconProfile`) resolves the owner via
  `Mod::UserLookup::ResolveUserById` (local cache -> API -> `ResolveUsername`
  + peer-ID check). On success it opens the profile (`showPeerInfo`); a cached
  user without a username still opens from cache. On any failure it copies the
  owner ID to the clipboard and shows `ID скопирован в буфер обмена.` / `ID
  copied to clipboard.`.
- `Копировать ID` / `Copy ID` (`st::menuIconCopy`) copies the pack set ID and
  shows the same toast; it is hidden while "Show dialog ID" is Hidden.

## Ads module

`ads/mod_ads.{h,cpp}` is an always-on ad blocker. `Mod::Ads::Hidden()` returns
`true`; there is no settings toggle yet, so a future toggle only needs to
replace that return value (or wire it to a stored setting). It covers four
places through thin official hooks:

- Channels and bot chats: `SponsoredMessages::canHaveFor(History*)`,
  `canHaveFor(HistoryItem*)` and `isTopBarFor(History*)` return false, so
  appended channel ads, injected ads, bot top-bar sponsored messages and
  sponsored media-view items are never loaded or shown, and
  `messages.getSponsoredMessages` is not sent.
- Sponsored channels in search: `PeerSearch::request()` skips
  `requestSponsored()`, so `contacts.getSponsoredPeers` is not sent and no
  sponsored channel rows appear in global search.
- Proxy/top-promoted channel: `PromoSuggestions::setTopPromoted()` forces the
  promoted history to null, so the proxy sponsor or top promoted channel is
  not pinned at the top of the chat list; regular promo suggestions keep
  working.
- News feed: `NewsFeed::requestAds()` marks ads finished and returns without
  sending `feed.getSponsoredMessages` (same approach as AyuGram commit
  `184c28d`), so no NewsAd widgets appear in For You or Added news.

## Localization module

`localization/` stores all user-facing strings for the custom modules in one
file, `mod_localization_strings.cpp` (parallel Russian/English table).
`mod_localization.h` declares the `String` keys and `Mod::Localization::Tr`;
`mod_localization.cpp` resolves the language from
`Lang::GetInstance().id()`: `ru`, `ru-*` and `ru_*` (case-insensitive) use
Russian, every other language uses English. `vibegram`, `streamermode`
(including its nested `phonespoiler` and `usernamespoiler` submodules),
`profileid`, `ttlmedia`, `buttoncopy`, `messagedetails`, `idlookup` and
`packowner` take their labels, menu items and toasts from this table; no
official language resources are modified.

## Brand module

`brand/mod_brand.h` is the single source of truth for user-visible branding:
`Name()` = `FurryGram`, `DesktopName()` = `FurryGram Desktop`,
`Tooltip(unread)`, `ReplaceLegacyName(text)` (replaces `Telegram` with the
brand name in localized menu labels), `ShortcutFileName()` =
`FurryGram.lnk`, and `EnsureAppShortcut()` (Windows Start Menu shortcut
validation/legacy migration, no-op elsewhere; implemented in
`brand/mod_brand.cpp`). Internal identifiers stay untouched on purpose:
`AppName`, `AppId`, AppUserModelID, tdata paths, default download folder and
update/signature constants keep their upstream values so existing profiles,
notifications and protocol handling continue to work. Code that displays the
application name to the user takes it from this module instead of repeating
string literals.

User-visible surfaces using the module: tray tooltip and context menu,
Windows taskbar thumbnail/title and jump list, Start Menu shortcut, About box
title, notification titles/preview, media controls application name, current
desktop session label in Devices, restore-saved-windows fallback titles,
autostart/Send To descriptions, registered tg:// URL scheme display names,
crash window text, and the FurryGram settings/version labels (localization
templates use `%1`). `lang/lang_instance.cpp` also passes default, reset and
parsed language-pack strings through `ReplaceLegacyDesktopName()`, so the
exact legacy client name "Telegram Desktop" becomes "FurryGram Desktop" in
every language while service references such as Telegram API, Telegram Stars,
Telegram Premium, telegram.org links and official crash-report download text
remain unchanged.

## Streamer Mode module

`streamermode/` is a Streamer Mode feature shown on the `Streamer Mode`
category page. Its toggle `Hide windows from streams` / `Скрывать окна в
стримах` persists in `tdata/vibegram.db` (`config` key
`streamermode.capture_enabled`; legacy `tdata/vibegram_streamer_capture` is
migrated). While enabled:

- every visible top-level window of the Telegram process (main and separate
  windows, media viewer windows, mini app windows, dialogs, menus and popups)
  is excluded from screen capture with `SetWindowDisplayAffinity(
  WDA_EXCLUDEFROMCAPTURE)` (fallback `WDA_MONITOR`), while staying completely
  normal on the local screen; there is no backdrop or overlay window;
- hidden internal Qt windows (tray message window, theme/screen observers,
  IME windows, etc.) are deliberately never touched: `ApplyWindow` requires
  `IsWindowVisible`, and a `SetWinEventHook(EVENT_OBJECT_CREATE..
  EVENT_OBJECT_HIDE)` callback applies affinity to visible windows as they
  show, restores it on `EVENT_OBJECT_HIDE` / destroy, and a 250 ms
  `EnumWindows` scan catches anything missed and restores vanished windows;
- the previous affinity of every tracked window is saved and restored when
  the toggle is turned off (or when the last controller window unregisters);
- `AddMainMenuToggle` is hooked into the left main menu (`window_main_menu.cpp`)
  right after the Night Mode row: a localized `Capture Guard` /
  `Защита от захвата` toggle (`st::menuIconStealth`, `st::mainMenuButton`)
  bound live to `CaptureBlurValue()` and writing back through
  `SetCaptureBlurEnabled`, so the sidebar and Settings switches stay in sync
  and share the same persisted state;
- `AddTrayToggle` adds the same switch to the Windows tray context menu as
  `Включить защиту от захвата` / `Enable Capture Guard`, changing to
  `Отключить защиту от захвата` / `Disable Capture Guard` while enabled.

The masking submodules `streamermode/phonespoiler/` and
`streamermode/usernamespoiler/` live inside the same module directory and are
shown in Streamer Mode under the `Masking` / `Маскировка` section. Their whole
expandable settings panel scaffold (header/toggle/arrow/widget subscription,
counter text, checkbox rows and ripple clicks) is built by
`streamermode/masking_settings_ui.{h,cpp}` (`MaskingUi::AddSettings`), and the
shared `HasSpoiler` entity check lives in `streamermode/masking_utils.h`;
each spoiler module only supplies its title, categories, state mapping and
callbacks.

In a full-screen capture (for example Discord screen share) the Telegram
windows disappear completely, and the captured area shows whatever is behind
them (desktop or other windows); capture APIs that treat display affinity
differently may show an empty/black area instead. The module is Windows-only
(`Supported()` is false elsewhere). It is deliberately isolated: to revert,
remove `mod/streamermode/`, its entries in `mod/CMakeLists.txt` and
`mod/localization/`, and the `Mod::StreamerMode::AddSettings` /
`AddMainMenuToggle` / `RegisterWindow` / `UnregisterWindow` calls (plus the
`window_main_menu.cpp` hook).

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
next-change timeout boundaries. `mod_phonespoiler` covers three-category
selection, counts, individual toggles and master select-all/clear-all
behavior. `mod_usernamespoiler` covers its two-category selection, counts,
individual toggles and master select-all/clear-all behavior. `mod_ttlmedia`
covers Russian/English language resolution with English fallback for other
languages, skip-mark-read rules for incoming TTL media, and Burn action
eligibility. `mod_buttoncopy` covers language resolution, callback/link
classification, rich callback menu detection, and action ordering.
`mod_profileid` covers language resolution, Hidden / Telegram API / Bot API
mode formatting for users/chats/channels, combined ID rules and the spoiler
flag. `mod_messagedetails` covers Russian/English language resolution and
English fallback, byte/duration formatting and text truncation. `mod_idlookup`
covers digit span scanning, length bounds and phone filtering;
`mod_userlookup` covers API URL building and resolved-ID matching;
`mod_packowner` covers owner ID decoding from pack IDs including the high-bit
marker corrections. They do not replace an application-level smoke test with
real accounts.

## Windows tray

`vibegram/mod_tray_icon.h` draws a transparent paper plane at the requested
system icon size. The taskbar theme selects the brand color. Telegram still
draws the unread dot in monochrome mode or the numeric badge in regular mode.
The tray tooltip is "FurryGram Desktop" (`Mod::Brand::Tooltip()`), with the
unread counter in parentheses when non-zero. The tray context menu replaces
"Telegram" with the brand name in its labels ("Открыть FurryGram" /
"Open FurryGram", "Закрыть FurryGram" / "Quit FurryGram") via
`Mod::Brand::ReplaceLegacyName()` and includes the Capture Guard
(`Защита от захвата`) toggle from `streamermode/`. When the main window title
has no chat or account name, it falls back to `Mod::Brand::Name()`, so the
Windows taskbar thumbnail hover title and native window title show "FurryGram"
plus the unread counter instead of "Telegram". The taskbar jump list task
registered in `platform/win/integration_win.cpp` passes the quit label
through `Mod::Brand::ReplaceLegacyName()`, so its context menu shows
"Закрыть FurryGram" / "Quit FurryGram". The taskbar application entry itself
is named after the Start Menu shortcut created by
`AppUserModelId::ValidateShortcut()`: it is now `FurryGram.lnk`
(`Mod::Brand::ShortcutFileName()`), and a legacy `Telegram.lnk` that
validates against this executable is removed during startup;
`Tray::create()` calls `Mod::Brand::EnsureAppShortcut()` on every launch so
migration does not depend on native notifications being initialized. The
window icon and the settings logo are independent.

## Side Menu

In Settings → FurryGram → Side Menu, drag rows to reorder them or drop
shortcuts onto a folder. Drag a child between root rows to move it back.
Drag by the left handle. Right-click to rename. Clearing an alias restores the localized name.
Deleting a folder promotes its children in order. Reset restores the default
order, names and visibility. Settings is always visible at the root.

The editor stores a single JSON array in `mainmenu.layout.v1` in the local
profile, shared across accounts. Each folder remembers its expanded state
by stable ID across renames, moves and restarts. New folders and older folders
without saved state start collapsed. Until the first save, visibility comes from
the existing `mainmenu.visible.<item>` keys. Keep IDs stable in `mod/mainmenu/`.
Unknown and duplicate buttons are ignored, missing ones appended. Only the
root can contain folders. Telegram still determines Wallet and News availability.

After updating Telegram check `Window::MainMenu::setupMenu`. Left-clicking a
visibility row should toggle only its switch; right-clicking it should open
the rename menu without changing visibility (including if the menu is dismissed).
The rename dialog uses Telegram's native name field and two footer buttons.
Delete a folder from its right-click menu and confirm; its items remain.
The help footer uses a native top divider without a bottom shadow; the settings
layer's bottom rounding uses the same theme divider background.
Dragging uses Telegram's native vertical-layout row shifts and easing:
the dragged row (or whole folder with children) follows the pointer, surrounding
rows move to open a gap (no redundant insertion line), and a folder is
highlighted only when nesting. Edge scrolling
works during a drag, and dropping outside the panel or losing the mouse grab
restores the original order. Moves persist only after a valid drop. The target
and gap calculation has standalone tests.
Move and rename a button, create a folder, drag a button in and out, then restart and verify
the order. Check that empty folders disappear from the actual menu, deleting
a folder preserves its buttons and hiding Night Mode or Capture Guard leaves
its state unchanged. Verify reset and access to Settings.

## Updating upstream

Keep upstream release tags as merge sources and keep feature code in `mod/`.
After merging a new upstream tag, resolve conflicts at the thin call sites in
the files listed above, rebuild, and rerun the module tests plus an account
smoke test (add at least a fourth account, restart, switch between accounts).

## Link cleaner (desktop)

Optional, disabled by default. In FurryGram settings, enable the tracking link
toggle to clean pasted single plain-text HTTP(S) URLs. Only known tracking keys
are removed. Equivalent browser HTML anchors and Telegram native single-link clipboard formats are also supported. Signed/authentication URLs, formatted clipboard content, file
attachments, typed links and drops retain their original behavior. The original
clipboard is never changed. A short animated message above the composer offers
restoring the original link; changing or sending the draft dismisses it, and
restoration validates the unchanged document and exact inserted text. Unit
tests cover exact query/fragment preservation.

The independent Paste links into selected text setting uses the existing
Telegram Ctrl+K formatting path when a single validated HTTP(S) URL is
pasted onto plain or inline-formatted text. It retains the label and its
formatting, and native undo works as for Ctrl+K. Multi-line/special-tag
selections, file drops, non-URL clipboard content and explicit plain paste
(Ctrl+Shift+V) retain ordinary paste behavior. Tracking cleanup and the
restore toast work with the hyperlink target, not its visible label.
The optional nested Without link previews toggle slides into view when
enabled; it uses Telegram's native draft-level preview removal flag after
reparsing the new entity (no preview request for this paste). Other normal
pastes are unchanged. Both settings default to off. The routing matrix is
covered by the link cleaner unit tests.

## Stable chat list (desktop)

Optional and off by default. In FurryGram settings, Stable chat list extends
Telegram's existing two-second movement freeze until the pointer leaves the
active normal chat list. New messages, previews and unread badges still update;
the native pending date reorder is applied on release. Search, background
windows and manual pinned-chat dragging are excluded. The toggle is persisted
in the shared SQLite config and the hold predicate has standalone tests.

## Cross-platform parity (desktop / Android)

Shared contract and module matrix are kept in sync with Android
(`D:\VibeGram\MODULE_PARITY_PLAN.md` is the audit source).

- Common modules with aligned contracts: `accounts`, `ads`, `auth`, `idlookup`,
  `lastseen`, `packowner`, `profileid`, `ttlmedia`, `updates`, `userlookup`,
  `vibegram`, `localization` (Android moved `ModStrings` to
  `org.telegram.mod.localization`).
- Desktop-only modules (documented platform scope): `buttoncopy`,
  `messagedetails`, `msghistory`, `msghistorycleanup`, `storage`,
  `streamermode` + `phonespoiler` + `usernamespoiler`.
- Android-only modules (documented platform scope): `screenshot` (opposite of
  desktop Streamer Mode capture privacy, not merged), `shitfixes`, `ModConfig`.
- `profileid` decision: modes `Hide / Telegram API / Bot API` and peer-ID
  formatting are identical on both platforms. Android additionally displays
  DC/city; desktop additionally has the spoiler toggle and join-date calendar
  button — these are documented platform-specific presentation extras, kept
  intentionally (core logic unchanged).
- Shared error/timeout contract: lookup API 5 s total deadline; lookup
  `contacts.resolveUsername` RPC 8 s; auth wait 10 s; auth HTTP 8 s total;
  each auth MTProto RPC 8 s; retries 3 s -> 5 s -> 10 s -> 30 s and stop after
  5 consecutive failures (explicit lookup starts a new cycle); terminal 401
  clears the stored token; 403 `user_blocked` -> Blocked, 429/`rate_limited`
  -> RateLimited, timeout -> Timeout, auth acquisition failure -> AuthError;
  auth status text is reactive; WebView auth tries `requestWebView` then
  `requestSimpleWebView`; identical RU/EN status strings.
- Backend `?key=piska123` is a temporary GET-only bypass and is not used by
  either client.
