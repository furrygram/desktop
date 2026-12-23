# ORIGINAL_CHANGES - Telegram Desktop

Audit log of changes made to official Telegram Desktop source files.

- Upstream source: tdesktop, tag v7.5.3 (2ace1e8945), branch mod
- Baseline for comparison: v7.5.3
- Current HEAD when verified: 04a5454c96 (2026-12-20)
- Rule: official files are upstream; every change below is a thin hook that
  delegates to D:\VibeGram\desktop\tdesktop\mod. All implementation,
  resources and tests live in mod/.
- Verification command (run in tdesktop):
  git diff --name-status v7.5.3..HEAD -- . ":(exclude)mod"

## Official files changed

### 2026-12-22: dialogs/dialogs_inner_widget.cpp
- Path: Telegram/SourceFiles/dialogs/dialogs_inner_widget.cpp
- Hook: delegate to Mod::StableChats at the native date-freeze timer, pointer entry, list switch, state change and drag release; release on hiding/list switch.
- Purpose: extend Telegram's existing two-second hover freeze only in the active, visible normal list while the setting is enabled and pointer remains over it. Keep native sort, unread updates, pin drag and leave behavior.
- Verify: enable Stable chat list, hover the conversation list for over two seconds, receive messages in another conversation, check no date reordering until pointer leaves; disable and verify native behavior.

### 2026-12-23: selected-text hyperlink paste
- Path: Telegram/SourceFiles/history/view/controls/history_view_webpage_processor.cpp.
- Hook: subscribe to a synchronous field-scoped preview-removal request from
  Mod::LinkCleaner (the existing message-field MIME hook is unchanged).
  Set the native draft removal flag before reparsing the new entity,
  then apply ordinary preview removal. No public upstream header changes.
- Verify: paste a single HTTP(S) URL over selected ordinary/bold text,
  check the label and target (Ctrl+K), undo, plain-paste with Ctrl+Shift+V,
  and enable the nested preview setting to confirm no card appears. With
  tracking cleanup enabled the restore action changes only the target.

### 2026-12-22: chat_helpers/message_field.cpp
- Path: Telegram/SourceFiles/chat_helpers/message_field.cpp
- Hook: before the original MIME handler (but after Telegram's special drag format), delegate safe single-link clipboard paste to Mod::LinkCleaner. Other MIME input follows the original handler unchanged.
- Purpose: intercept message-field paste while preserving the original file and rich-text handlers.
- Verify: enable the settings toggle, paste an HTTP(S) URL with utm_source, and check its query; disable and repeat.

### 1. CMakeLists.txt
- Change: added one line at the end: add_subdirectory(mod)
- Purpose: build custom modules and tests from mod/ without listing custom
  sources in the upstream build files.
- Introduced in commit: 33435dce94

### 2. Telegram/SourceFiles/boxes/premium_preview_box.cpp
- Change: added include "mod/accounts/mod_accounts.h"; wrapped the account
  limit entry in DoubledLimitsPreviewBox() with
  if (Mod::Accounts::ShowPremiumAccountLimit()) { ... }.
- Purpose: hide the Telegram Premium account-limit promotion because the limit
  is removed by mod/accounts.
- Introduced in commit: 33435dce94

### 3. Telegram/SourceFiles/info/settings/info_settings_widget.cpp
- Change: added include "mod/vibegram/mod_vibegram.h"; added
  || Mod::VibeGram::IsOwnSettingsSection(_type) to the exception list in
  Widget::desiredShadowVisibility().
- Purpose: VibeGram Settings page has no forced top shadow/separator line,
  matching AyuGram (together with empty section title() in mod/vibegram).
- Introduced in commit: 28a21c5bac

### 4. Telegram/SourceFiles/main/main_domain.cpp
- Change: added include "mod/accounts/mod_accounts.h";
  - Domain::add(): Expects(_accounts.size() < kPremiumMaxAccounts) replaced
    with Expects(Mod::Accounts::CanAdd(_accounts.size()));
  - Domain::maxAccounts(): returns Mod::Accounts::EffectiveLimit(int(premiumCount))
    instead of std::min(int(premiumCount) + kMaxAccounts, kPremiumMaxAccounts).
- Purpose: remove the hard account-count/premium limit while leaving the
  arithmetic guard inside mod/accounts.
- Introduced in commit: 33435dce94

### 5. Telegram/SourceFiles/settings/sections/settings_information.cpp
- Change: added include "mod/accounts/mod_accounts.h"; in
  AccountsList::rebuild() the Add Account button visibility uses
  Mod::Accounts::CanAdd(count) instead of count < kPremiumMaxAccounts.
- Later username-spoiler hook (commit 92bad16640): the Edit Profile username
  AddRow() call now passes markedValue = true (the existing official parameter)
  so the right label uses CreateRightLabel's marked renderer for the username
  spoiler and the copy menu receives *forcopy text.
- Purpose: keep Add Account available beyond the old premium limit (no paid
  limit anymore); render the username spoiler in Edit Profile and keep its
  copy action functional.
- Note: this file was also temporarily touched by preview-mode commits
  f14d8b874a and 00b688a6d8; that preview hook was fully removed in
  00b688a6d8. The mod/accounts and username-spoiler hooks remain.
- Introduced in commit: 33435dce94 (username hook in 92bad16640)

### 6. Telegram/SourceFiles/settings/sections/settings_main.cpp
- Change: added include "mod/vibegram/mod_vibegram.h"; added
  Mod::VibeGram::AddSettingsMenuEntry(builder); at the start of
  BuildSectionButtons().
- Purpose: register the "VibeGram Settings" menu item/section from the module.
- Later phone-spoiler hooks (commit e5e7667b66):
  - added include "mod/streamermode/phonespoiler/mod_phone_spoiler.h";
  - Cover::initViewers() subscribes to Mod::PhoneSpoiler::SelfPhoneHiddenValue
    instead of only session settings phoneNumberHiddenValue(), so the cover
    phone refreshes live when the module selection changes;
  - Cover::updatePhoneText() calls Mod::PhoneSpoiler::DecoratePhoneNow();
  - SetupValidatePhoneNumberSuggestion() computes the formatted phone and
    title string, then calls Mod::PhoneSpoiler::DecoratePhoneTitle() on the
    subsection title label so the phone in "Is ... still your number?" is
    covered by the spoiler.
- Later username-spoiler hooks (commits 1b22e2becb and 92bad16640):
  - added include "mod/streamermode/usernamespoiler/mod_username_spoiler.h";
  - Cover::initViewers() username label now passes the already-decorated
    TextWithEntities value to tr::link (using tr::marked for the empty
    "add username" branch) instead of rebuilding from plain value.text, so
    the spoiler entity from UsernameValue survives on the cover;
  - the cover username click callback is installed through
    Mod::UsernameSpoiler::OverrideLinkClickHandlerPreservingSpoilers instead
    of FlatLabel::overrideLinkClickHandler, so an unrevealed spoiler click is
    passed to SpoilerClickHandler (revealing it) and only the next click runs
    the original copy/open-usernames callback.
- Introduced in commit: e177f4845c (later phone hooks in e5e7667b66, username
  hooks in 1b22e2becb/92bad16640)

### 7. Telegram/SourceFiles/storage/storage_domain.cpp
- Change: added include "mod/accounts/mod_accounts.h";
  - stored accounts count validated with Mod::Accounts::ValidStoredCount(count)
    instead of (count <= 0 || count > kPremiumMaxAccounts);
  - stored account indices validated with
    Mod::Accounts::ValidStoredIndex(index) instead of index < kPremiumMaxAccounts.
- Purpose: allow loading tdata with more accounts than the old premium cap.
- Introduced in commit: 33435dce94

### 8. Telegram/SourceFiles/tgw/tgw_storage.cpp
- Change: added <QtCore/QDir>; rewrote EraseDomainStorage() to discover account
  folders (any tdata directory containing a tgw/ subfolder) and erase their
  tgw storage, instead of looping indices up to Main::Domain::kPremiumMaxAccounts.
- Purpose: correct cleanup when account limits/indices are no longer bounded by
  the old premium cap.
- Introduced in commit: 33435dce94

### 9. Telegram/SourceFiles/data/data_user.cpp
- Change: added include "mod/lastseen/mod_lastseen.h"; in
  UserData::updateLastseen() added
  Mod::LastSeen::OnStatusUpdated(this, _lastseen, value); right after the
  equality early-return and before assigning _lastseen.
- Purpose: let the RAM-only approximate-last-seen tracker observe every
  online/offline status transition without changing official status storage.
- Introduced in commit: ca49aab850

### 10. Telegram/SourceFiles/data/data_peer_values.cpp
- Change: added include "mod/lastseen/mod_lastseen.h"; added optional module
  calls before official fallbacks:
  - OnlineChangeTimeout(user, now): after the bot/service early-return, use
    Mod::LastSeen::OnlineChangeTimeout(user, now) when it returns a value;
  - OnlineText(user, now): after OnlineTextSpecial(user), use
    Mod::LastSeen::OnlineText(user, now) when it returns a value;
  - OnlineTextFull(user, now): after OnlineTextSpecial(user) and before
    OnlineTextCommon(...), use Mod::LastSeen::OnlineTextFull(user, now) when it
    returns a value.
- Purpose: show the approximate "~..." last-seen text only for hidden offline
  statuses that have a RAM observation, keep official wording for exact
  visible statuses, and tick the chat-header refresh timer at the next
  minute/hour/day boundary for approximate times.
- Introduced in commit: ca49aab850

### 11. Telegram/SourceFiles/info/profile/info_profile_values.cpp
- Change: added include "mod/streamermode/phonespoiler/mod_phone_spoiler.h";
  PhoneValue() now passes its original producer through
  Mod::PhoneSpoiler::DecoratePhoneValue(user, value); PhoneWithSpoilerValue()
  delegates to the same module function.
- Later change (commit 1b22e2becb): added include
  "mod/streamermode/usernamespoiler/mod_username_spoiler.h"; UsernameValue() now wraps its
  mapped producer through
  Mod::UsernameSpoiler::DecorateUsernameValue(peer, value).
- Purpose: apply the spoiler reactively to every PhoneValue consumer (own and
  other profile phone rows, Edit Profile row, URL-auth confirmation) and keep
  the official self phoneNumberHidden setting working without double wrapping;
  cover own/other usernames in profile, Edit Profile, settings cover and other
  non-chat UsernameValue consumers.
- Introduced in commit: e5e7667b66 (username hook in 1b22e2becb)

### 12. Telegram/SourceFiles/boxes/peers/edit_contact_box.cpp
- Change: added include "mod/streamermode/phonespoiler/mod_phone_spoiler.h"; contact edit
  Cover status now calls
  _status->setMarkedText(Mod::PhoneSpoiler::DecoratePhoneNow(_user, tr::marked(status))).
- Purpose: cover the other user's phone number in the edit-contact dialog when
  the "Other users' phone numbers" category is selected.
- Introduced in commit: e5e7667b66

### 13. Telegram/SourceFiles/boxes/peers/peer_short_info_box.cpp
- Change: added include "mod/streamermode/phonespoiler/mod_phone_spoiler.h"; the Mobile row
  in PeerShortInfoBox::prepareRows() now uses
  Mod::PhoneSpoiler::DecorateSelectedPhoneValue(_type == PeerShortInfoType::Self, phoneValue()).
- Later change (commit 1b22e2becb): added include
  "mod/streamermode/usernamespoiler/mod_username_spoiler.h"; the username row uses
  Mod::UsernameSpoiler::DecorateSelectedUsernameValue(_type == PeerShortInfoType::Self, usernameValue()).
- Purpose: cover phone and username in the short-info popup with the matching
  own/other category.
- Introduced in commit: e5e7667b66 (username hook in 1b22e2becb)

### 14. Telegram/SourceFiles/history/view/media/history_view_contact.cpp
- Change: added include "mod/streamermode/phonespoiler/mod_phone_spoiler.h";
  - AddContactClickHandler only sets dragText with the formatted phone when
    SharedContactPhonesHidden() is false;
  - VcardBoxFactory always keeps all vCard items and returns a factory for any
    non-empty vcardItems (so clicking the card opens the contact details menu
    even if all items are phones); when SharedContactPhonesHidden() is true,
    phone labels use
    label->setMarkedText(Mod::PhoneSpoiler::DecorateSharedContactPhone(
      tr::marked(Ui::FormatPhone(value))))
    so the menu shows the phone under a TG-spoiler (FlatLabel supplies its own
    repaint context); when false phone rows keep the original plain FlatLabel;
  - Contact::Contact always builds _phoneLines with the original
    Text::String::setText (no spoiler entities) and subscribes to
    Mod::PhoneSpoiler::SelectionValue() | map(sharedContacts) |
    distinct_until_changed | skip(1), calling
    history()->owner().requestViewResize(_parent) on changes via the
    _selectionLifetime member (declared in history_view_contact.h);
  - Contact::countOptimalSize() and Contact::draw() read
    SharedContactPhonesHidden() dynamically: when true phone lines are ignored
    for size/separator and skipped in draw, and the name line is vertically
    centered by offsetting tshift with
    std::max(0, (inner.height() - lineHeight) / 2); when false the original
    layout, name position and visible phone lines are unchanged.
- History: commit e5e7667b66 initially wrapped shared-contact phones in the
  spoiler decorator; commit 4b4878050a supplied Ui::Text::MarkedContext with a
  repaint callback to avoid the SpoilerAnimation "_repaint != nullptr"
  assertion; commit 879b8ddea9 switched to omitting phones from the card and
  vCard rows; commit d0bb4952c4 restored the menu factory and centered on
  _phoneLines.empty(). e0e5be1c0d is the final behavior: card omits phones
  dynamically with live resize updates, contact details menu opens with
  spoiler-covered phone rows, and category-off keeps the original card/menu.
- Purpose: with "Shared contacts" enabled remove phone numbers from the
  shared-contact message card, center the name, keep the contact details menu
  clickable with spoiler-protected phone rows, and update the card live when
  the setting changes; with it disabled keep official normal behavior.
- Introduced in commit: e5e7667b66 (final shared-contact behavior in e0e5be1c0d)

### 15. Telegram/SourceFiles/history/view/history_view_contact_status.cpp
- Change: added include "mod/streamermode/phonespoiler/mod_phone_spoiler.h"; the
  share-my-phone-number confirmation uses
  Mod::PhoneSpoiler::DecoratePhoneNow(self, tr::marked(Ui::FormatPhone(...)))
  instead of a plain marked phone.
- Purpose: cover the user's own phone in that confirmation when the "My phone
  number" category is selected.
- Introduced in commit: e5e7667b66

### 16. Telegram/SourceFiles/info/profile/info_profile_actions.cpp
- Change: added include "mod/streamermode/usernamespoiler/mod_username_spoiler.h";
  UsernamesSubtext() wraps its combined producer in
  Mod::UsernameSpoiler::DecorateUsernamesSubtextValue(peer, result).
- Later change (commit 92bad16640): usernameLine.text and
  usernameLine.subtext install their UsernamesLinkCallback through
  Mod::UsernameSpoiler::OverrideLinkClickHandlerPreservingSpoilers instead of
  FlatLabel::overrideLinkClickHandler, which used to swallow clicks on the
  SpoilerClickHandler (empty url -> callback copied the link instead of
  revealing the spoiler).
- Purpose: cover secondary usernames shown in the profile username subtext
  with the matching own/other username category; the mapped subtext rebuilds
  links from plain strings, so the producer wrapper re-applies the spoiler
  over the usernames portion; make the first click on a hidden profile
  username reveal the spoiler and the next click perform the original
  copy/open action.
- Introduced in commit: 1b22e2becb (click fix in 92bad16640)

### 17. Telegram/SourceFiles/boxes/peers/edit_peer_usernames_list.cpp
- Change: added include "mod/streamermode/usernamespoiler/mod_username_spoiler.h";
  UsernamesList::Row constructor takes an extra bool self argument, and
  rebuild() passes _peer->isSelf() to the Row.
- Later crash fix (commit 4b4878050a): _title is default-constructed and
  filled in the Row constructor body with
  _title.setMarkedText(_st.nameStyle,
  Mod::UsernameSpoiler::DecorateSelectedUsernameNow(self, tr::marked('@' + data.username)),
  kDefaultTextOptions, Ui::Text::MarkedContext{ .repaint = [this] { update(); } }).
  The previous TextWithEntities constructor overload used an empty
  MarkedContext, which would give the standalone Text::String spoiler
  animation a null repaint callback and assert when spoilers are shown.
- Purpose: cover @usernames in the username-management list with the own/other
  username spoiler category without touching chat rendering.
- Introduced in commit: 1b22e2becb (crash fix in 4b4878050a)

### 18. Telegram/SourceFiles/history/view/media/history_view_contact.h
- Change: added include "rpl/rpl.h" and private member
  rpl::lifetime _selectionLifetime in Contact.
- Purpose: own the Mod::PhoneSpoiler::SelectionValue() subscription for live
  shared-contact card updates tied to the Contact media lifetime.
- Introduced in commit: e0e5be1c0d

### 19. Telegram/SourceFiles/apiwrap.cpp
- Change: added include "mod/ttlmedia/mod_ttlmedia.h"; both
  ApiWrap::markContentsRead overloads early-skip incoming unread TTL media via
  Mod::TtlMedia::SkipMarkContentsRead(item), so neither local
  item->markContentsRead(true) nor the MTPmessages_ReadMessageContents request
  is sent while viewing.
- Purpose: open self-destructing media without marking read or burning it on
  the server; only the explicit Burn context action sends ReadMessageContents
  and clears the item's media locally via clearMediaAsExpired() in the module.
- Introduced in commit: 4c616c7063 (final skip behavior in c718e18760)

### 20. Telegram/SourceFiles/history/history_item.cpp
- Change: added include "mod/ttlmedia/mod_ttlmedia.h";
  - clearMediaAsExpired returns early for incoming unread TTL media when
    Mod::TtlMedia::Enabled(), preventing viewer-close/playback-stop local
    clearing of still-unread media without changing normal expiry for other
    items;
  - forbidsSaving returns !Mod::TtlMedia::Enabled() for media with
    ttlSeconds() so TTL media can be copied/saved/downloaded (forbidsForward
    and paid-media checks remain).
- History: commit 4c616c7063 briefly added ShowTtlMediaAsExpired /
  isTtlCoveredMedia / clearMediaAsExpired local-preservation branches; commit
  c718e18760 removed those so nothing is saved locally or converted into a
  normal message, leaving only the unread guard and saving allowance above.
- Purpose: view self-destructing media repeatedly without sending server burn
  and without persisting expiring messages locally; enable save/copy menus.
- Introduced in commit: 4c616c7063 (corrected in c718e18760)

### 21. Telegram/SourceFiles/chat_helpers/ttl_media_layer_widget.cpp
- Change: added include "mod/ttlmedia/mod_ttlmedia.h";
  - PreviewWrap close button always uses tr::lng_close() for incoming TTL
    voice/round viewer;
  - incoming voice/round tooltip uses localized
    Mod::TtlMedia::RichText(ExpiringVoiceNote/ExpiringVideoNote);
  - PreviewWrap::paintElement only masks incoming unread round video content
    when !Mod::TtlMedia::Enabled(), which is false for the always-on module.
- Purpose: allow unlimited replay of self-destructing circles/voice messages
  and localize the infinite-playback notes.
- Introduced in commit: 4c616c7063

### 22. Telegram/SourceFiles/media/view/media_view_overlay_widget.cpp
- Change: added include "mod/ttlmedia/mod_ttlmedia.h";
  - OverlayWidget::refreshTtlBadge uses localized
    Mod::TtlMedia::RichText(OnceVideoNote/OncePhotoNote) for incoming
    single-view photo/video tooltips instead of lng_ttl_video_tooltip_in /
    photo_tooltip_in;
  - the Create new sticker condition allows messageMedia->ttlSeconds() while
    Mod::TtlMedia::Enabled() (4c616c7063 initially only localized the tooltip;
    c718e18760 enabled the sticker action and saving/copy menus via the
    HistoryItem::forbidsSaving change).
- Purpose: show localized "can be viewed indefinitely" text on the once-media
  badge tooltip and expose normal copy/save/sticker actions for TTL media;
  Forward stays hidden because MediaPhoto/MediaFile::allowsForward still
  rejects TTL media.
- Introduced in commit: 4c616c7063 (menu actions in c718e18760)

### 23. Telegram/SourceFiles/history/view/history_view_context_menu.cpp
- Change: added include "mod/ttlmedia/mod_ttlmedia.h";
  - AddMessageActions calls Mod::TtlMedia::AddBurnAction(menu, request.item)
    when request.item exists;
  - ItemHasTtl returns ttlSeconds() > 0 && !Mod::TtlMedia::Enabled() (so false
    while the module is enabled), allowing AddSaveSoundForNotifications and
    AddSaveDocumentAction (Save sound / Save as) for TTL voice and round
    messages in both context-menu paths; Forward remains governed by
    allowsForward and stays hidden for TTL;
  - AddPhotoActions uses Mod::TtlMedia::SavePhotoWithDialog(photo, contextId)
    and Mod::TtlMedia::CopyPhotoToClipboard(photo, contextId) so an unloaded
    TTL photo (including an unopened one) is fetched before saving/copying
    instead of silently doing nothing;
  - FillContextMenuItems makes lnkPhoto/lnkDocument mutable and calls
    Mod::TtlMedia::ResolveContextMedia(item, lnkPhoto, lnkDocument), so an
    unopened TTL photo/video without kPhotoLinkMediaProperty /
    kDocumentLinkMediaProperty still gets its Save image/Copy image or
    Save as context actions.
- Purpose: expose the localized Burn/«Сжечь» action, enable save actions for
  TTL voice/round messages without adding Forward, and make Save image/Copy
  image/Save as work for unopened TTL photos and videos.
- Introduced in commit: 4c616c7063 (save-menu allowance in c718e18760; photo
  actions and media resolution in 6138576137)

### 24. Telegram/SourceFiles/history/history_inner_widget.cpp
- Change: added include "mod/ttlmedia/mod_ttlmedia.h";
  - before the empty-menu check in HistoryInner::showContextMenu(), calls
    Mod::TtlMedia::AddBurnAction(_menu, leaderOrSelf) when leaderOrSelf exists
    and no selection is active;
  - addPhotoActions shows Save image/Copy image for a TTL photo even when its
    large size is not loaded yet, and performs the delayed save/copy through
    Mod::TtlMedia::SavePhotoWithDialog(photo, itemId) /
    CopyPhotoToClipboard(photo, itemId); loaded photos keep the original
    savePhotoToFile/copyContextImage path;
  - lnkPhoto/lnkDocument are mutable and passed through
    Mod::TtlMedia::ResolveContextMedia(_dragStateItem, lnkPhoto, lnkDocument),
    so an unopened TTL photo is recognized as a photo and gets the same
    Save image/Copy image actions as a normal photo.
- Purpose: expose the localized Burn/«Сжечь» action in the chat right-click
  context menu for incoming unread TTL media and make the unopened TTL photo
  menu identical to a normal photo for saving/copying.
- Introduced in commit: 4c616c7063 (photo save/copy for unopened TTL photos
  in 6138576137)

### 25. Telegram/SourceFiles/data/data_media_types.cpp
- Change: added include "mod/ttlmedia/mod_ttlmedia.h"; in MediaFile's
  constructor, `if (_ttlSeconds)` became
  `if (_ttlSeconds && !Mod::TtlMedia::Enabled())` around
  `_document->setForbidsFileSave()`.
- Purpose: TTL documents are no longer marked FileSaveForbidden while the
  always-on module is enabled, so "Save as..." on an unopened TTL video
  actually downloads and saves the file instead of silently returning.
- History: c718e18760 briefly tried to enable Forward for TTL media here and
  was reverted; 6138576137 adds only the file-save allowance.
- Introduced in commit: 6138576137

### 26. Telegram/SourceFiles/core/update_checker.cpp
- Change: added include "mod/updates/mod_updates.h"; UpdaterDisabled() returns
  `Mod::Updates::Disabled() || UpdaterIsDisabled` (the module returns true).
- Purpose: permanently disable the official Telegram Desktop updater in
  VibeGram regardless of build flags: no «Update Telegram» button in the left
  column, no update checking/downloading, no Settings update section, and no
  updater installation on restart. The left button itself is drawn in
  dialogs/dialogs_widget.cpp (checkUpdateStatus / BottomButton _updateTelegram)
  only while !Core::UpdaterDisabled(); this hook keeps that guard true.
- Build config: scripts/configure.cmd now explicitly passes
  `-DDESKTOP_APP_DISABLE_AUTOUPDATE=ON` (in addition to this runtime guard).
- Introduced in commit: ab58cce84c
- Note: ui/boxes/confirm_phone_box.cpp was briefly considered but is built in
  td_ui (no mod include path); its hook was fully reverted and it is unchanged
  versus v7.5.3.

### 27. Telegram/SourceFiles/history/history_inner_widget.cpp
- Change: added include "mod/buttoncopy/mod_button_copy.h";
  - HistoryInner::showContextMenu() calls
    Mod::ButtonCopy::ShowRichCallbackMenu(this, _menu, link, e->globalPos())
    right after the frozen-error check; when true it accepts the event and
    returns, so a rich button with callback data gets a custom two-item menu;
  - computes buttonLink = Mod::ButtonCopy::IsButtonLink(link), keeps
    actionText empty for buttons, suppresses the generic Copy text/Translate
    block for button links, and calls
    Mod::ButtonCopy::AddContextActions(_menu.get(), link) before the stock
    actionText branch (Copy name + Copy callback/Copy link at the same place
    where a URL button's Copy link appeared).
- Purpose: give regular inline keyboard buttons the copy-name and
  copy-callback/copy-link actions inside the normal message context menu, and
  give rich callback buttons their own two-item menu.
- Introduced in commit: 300944e356 (TTL hooks in the same file: section 24)

### 28. Telegram/SourceFiles/history/view/history_view_context_menu.cpp
- Change: added include "mod/buttoncopy/mod_button_copy.h";
  - AddCopyLinkAction() first calls
    Mod::ButtonCopy::AddContextActions(menu, link) and returns when the link is
    a recognised button (adds Copy name plus Copy callback / Copy link / stock
    copy action), otherwise keeps the stock link-copy path;
  - AddPostLinkAction() treats any Mod::ButtonCopy::IsButtonLink(request.link)
    as already having its copy action, like links with copy text, so the
    generic Copy message/post link action is not duplicated.
- Purpose: module actions appear at the standard copy-link position in the
  ListWidget message menu; non-button links keep upstream behaviour.
- Introduced in commit: 300944e356 (TTL hooks in the same file: section 23)

### 29. Telegram/SourceFiles/history/view/history_view_list_widget.cpp
- Change: added include "mod/buttoncopy/mod_button_copy.h"; ListWidget::
  showContextMenu() calls Mod::ButtonCopy::ShowRichCallbackMenu(this, _menu,
  link, e->globalPos()) after the frozen-error check; when true it accepts the
  event and returns.
- Purpose: right-click on a rich button with callback data shows only the
  custom Copy name / Copy callback menu instead of the full message menu.
- Introduced in commit: 300944e356

### 30. Telegram/SourceFiles/iv/markdown/iv_markdown_button_row.cpp
- Change: added include "mod/buttoncopy/mod_button_copy.h";
  RichPageButtonClickHandler now also inherits Mod::ButtonCopy::Provider and
  implements buttonInfo() returning Mod::ButtonCopy::FromButton(*lookup(),
  true) or an empty ButtonInfo.
- Purpose: expose the live rich button-row record (title, type, payload) to
  the button copy module without changing upstream copying/tooltips.
- Introduced in commit: 300944e356

### 31. Telegram/SourceFiles/iv/markdown/iv_markdown_article_text.cpp
- Change: added include "mod/buttoncopy/mod_button_copy.h";
  InlineButtonClickHandler now also inherits Mod::ButtonCopy::Provider and
  implements buttonInfo() via
  Mod::ButtonCopy::FromInlineButtonData(_data).
- Purpose: expose rich inline button entities to the button copy module so
  their copy-name/copy-callback menus and copy-link action work as well.
- Introduced in commit: 300944e356

### 32. Telegram/SourceFiles/info/profile/info_profile_actions.cpp
- Change: added include "mod/profileid/mod_profile_id.h";
  - legacy `ShowPeerIdBelowAbout` checks in AboutWithAdvancedValue(), the
    joined-date spacing branch and SetupAboutPeerIdDrag() are gated with
    Mod::ProfileId::LegacyBelowAboutEnabled() (the module returns false), so
    the old below-about ID text/drag link never appears;
  - DetailsFiller::makeInfo() defines addProfileIdRow(peer): it calls
    addInfoOneLine(rpl::single(u"ID"_q),
    Mod::ProfileId::ValueForPeer(peer), Mod::ProfileId::CopyIdText()) once for
    the Telegram API ID block (code-styled clickable ID, optionally wrapped in
    EntityType::Spoiler), then creates a Ui::IconButton child next to it with
    st::infoProfileLabeledButtonQr geometry and
    setIconOverride(&st::menuIconBot, &st::menuIconBot) plus
    setIconColorOverride(st::windowActiveTextFg->c) (same blue as QR, no QR
    fallback on hover), accessible name/tooltip from
    Mod::ProfileId::BotCopyLabel(), fits the block with fitLabelToButton, and
    on click copies Mod::ProfileId::BotApiIdForPeer(peer) via
    TextUtilities::SetClipboardText and shows the localized
    Mod::ProfileId::BotCopiedToast() toast. It is called for the user/bot
    branch after the about row and for non-topic non-user peers (channels,
    groups, supergroups) after their about row.
- Purpose: add the VibeGram-controlled single profile ID block (Telegram API
  ID) with a side bot-icon copy button for the Bot API ID, optional spoiler
  for the ID text, and prevent the legacy experimental option from showing a
  second ID in parallel.
- Introduced in commit: b784dfde4e (single block with Bot copy button in
  18ea331d5d)
- Later change (commit e00457b97e): removed the side bot-icon copy button,
  BotCopyLabel/BotApiIdForPeer usage and the Bot API copied toast; added
  includes <QtCore/QPointer> and "ui/widgets/tooltip.h"; addProfileIdRow now
  shows one ID from Mod::ProfileId::ValueForPeer() according to the selected
  Hide / Telegram API / Bot API mode, and for channels/chats only creates a
  calendar IconButton (st::infoProfileLabeledButtonQr with
  setIconOverride(&st::menuIconCalendar, &st::menuIconCalendar) tinted
  st::windowActiveTextFg). Clicking it shows an ImportantTooltip from
  Mod::ProfileId::JoinDateText() with the localized subscription/creation date
  (ChannelData::inviteDate with ChannelData::date / ChatData::date fallback);
  the tooltip closes on outside click and deletes itself on hide. User and bot
  profiles keep no side button.

### 33. Telegram/SourceFiles/settings/settings_experimental.cpp
- Change: added includes "mod/profileid/mod_profile_id.h" and
  "mod/vibegram/mod_vibegram.h"; AddOption()/SetupExperimental() now receive
  the SessionController; the "Show Peer IDs in Profile" option
  (Info::Profile::kOptionShowPeerIdBelowAbout) stays in the "Profile"
  category list, but for option.id() == "show-peer-id-below-about" the row is
  created without toggleOn()/toggledChanges() and gets a click handler that
  sets the highlight control id to Mod::ProfileId::SettingsControlId(),
  calls controller->showSettings(Mod::VibeGram::SettingsSectionId()) and
  activates the window.
- Purpose: keep the experimental entry itself, remove only its toggle, and
  make clicking it jump to VibeGram Settings with the "Show dialog ID" selector
  block highlighted (AyuGram-style referrer). The target block registers highlight
  id "vibegram/show_profile_id" with the default rectangular highlight
  (radius 0, no rounded corners) through its SearchEntry.
- Later change (commit f985ddfb9e): the referrer click now opens
  Mod::VibeGram::NotSortedSectionId() instead of the VibeGram main section,
  because the ID display selector (same highlight id
  "vibegram/show_profile_id") moved to the separate Not Sorted category page.
- Legacy direct option display remains gated off by
  Mod::ProfileId::LegacyBelowAboutEnabled() in section 32.
- Introduced in commit: 5d916701f8

### 34. Telegram/SourceFiles/history/view/history_view_context_menu.cpp
- Change: added include "mod/messagedetails/mod_message_details.h"; at the end
  of FillContextMenuItems(), for a single message (`item &&
  request.selectedItems.empty()`), calls
  Mod::MessageDetails::AddAction(result.get(), item,
  list->controller().get()).
- Purpose: append the localized "Информация о сообщении" / "Message info"
  item with st::menuIconInfo at the very bottom of the message context menu
  and open the message details box.
- Verification: send any message, open its context menu and check the info
  item is the last entry and opens the details box.
- Introduced in commit: 4fe2191dbb

### 35. Telegram/SourceFiles/history/history_inner_widget.cpp
- Change: added include "mod/messagedetails/mod_message_details.h"; in
  HistoryInner::showContextMenu(), inside the existing `leaderOrSelf &&
  !hasSelected` block after Mod::TtlMedia::AddBurnAction, calls
  Mod::MessageDetails::AddAction(_menu.get(), leaderOrSelf,
  _controller.get()).
- Purpose: the same details item in the legacy HistoryInner context menu.
- Verification: right-click a single message in the legacy history view and
  check the info item is shown at the end and opens the details box.
- Introduced in commit: 4fe2191dbb

### 36. Telegram/SourceFiles/data/components/sponsored_messages.cpp
- Change: added include "mod/ads/mod_ads.h"; SponsoredMessages::canHaveFor(History*),
  canHaveFor(HistoryItem*) and isTopBarFor(History*) return false immediately
  when Mod::Ads::Hidden() is true.
- Purpose: hide and stop loading sponsored messages in channels (appended or
  injected ads) and bots (top-bar ads), including sponsored media-view ads via
  canHaveFor(HistoryItem*); the client does not send
  messages.getSponsoredMessages requests.
- Verification: open a public channel with ads and a bot chat with a sponsored
  top bar; no sponsored items/bars or requests should appear.
- Introduced in commit: 94b8d87cae

### 37. Telegram/SourceFiles/api/api_peer_search.cpp
- Change: added include "mod/ads/mod_ads.h"; PeerSearch::request() marks the
  sponsored part ready without calling requestSponsored() when
  Mod::Ads::Hidden() is true.
- Purpose: hide sponsored channel entries in global search results and avoid
  sending contacts.getSponsoredPeers.
- Verification: search for a query >= 4 characters that previously returned a
  sponsored channel; only regular results remain.
- Introduced in commit: 94b8d87cae

### 38. Telegram/SourceFiles/data/components/promo_suggestions.cpp
- Change: added include "mod/ads/mod_ads.h"; PromoSuggestions::setTopPromoted()
  replaces a non-null promoted history with nullptr when Mod::Ads::Hidden() is
  true.
- Purpose: hide the proxy-sponsored / top-promoted channel pinned at the top of
  the chat list, while keeping pending, custom and birthday promo suggestions
  working.
- Verification: connect through an MTProto/Web proxy whose promo data contains
  a sponsor channel; it is not inserted into the chat list.
- Introduced in commit: 94b8d87cae

### 39. Telegram/SourceFiles/api/api_news_feed.cpp
- Change: added include "mod/ads/mod_ads.h"; NewsFeed::requestAds() sets
  _adsFinished = true and returns without sending feed.getSponsoredMessages
  when Mod::Ads::Hidden() is true (same approach as AyuGram commit 184c28d).
- Purpose: hide sponsored ads in the News feed and avoid ad requests.
- Verification: open News (For You / Added); no NewsAd rows appear and no
  feed.getSponsoredMessages request is sent.
- Introduced in commit: 94b8d87cae

### 40. Telegram/SourceFiles/ui/menu_icons.style
- Change: added the icon alias
  `menuIconCalendar: icon {{ "menu/calendar", menuIconColor }};` next to the
  existing menu icons.
- Purpose: expose the already shipped menu/calendar image as
  `st::menuIconCalendar` for the profile join-date calendar button.
- Introduced in commit: e00457b97e

### 41. Telegram/SourceFiles/core/local_url_handlers.cpp
- Change: added include "mod/localization/mod_localization.h"; the
  CopyPeerId() toast text now uses
  Mod::Localization::Tr(Mod::Localization::String::IdCopiedToast) instead of a
  hardcoded English literal.
- Purpose: localize the toast shown after copying a profile ID in Russian and
  other-language clients (Russian for Russian clients, English otherwise).
- Later change (commit 4a6a453cb1): added include "mod/idlookup/mod_idlookup.h";
  InternalUrlHandlers() maps "^user:([0-9]{1,11})$" to
  Mod::IdLookup::OpenByLocalUrl, opening the numeric ID preview popup.
- Introduced in commit: e00457b97e

### 42. Telegram/SourceFiles/window/window_controller.cpp
- Change: added include "mod/streamermode/mod_streamermode.h";
  Controller::Controller(CreateArgs &&) calls
  Mod::StreamerMode::RegisterWindow(&_widget) right after _widget.init();
  Controller::~Controller() calls
  Mod::StreamerMode::UnregisterWindow(&_widget) before clearing the widget.
- Purpose: wake the Streamer Mode module when a controller window is
  created/destroyed; the module itself tracks the visible top-level windows of
  the Telegram process and excludes them from screen capture with
  WDA_EXCLUDEFROMCAPTURE (no backdrop/overlay), skipping hidden Qt helper
  windows and restoring the previous affinity when hidden, disabled or when
  the last controller unregisters.
- Verification: enable "Hide windows from streams" in Streamer Mode and
  share the whole screen in Discord; the local Telegram windows remain normal
  while all of them (main, media viewer, mini apps, dialogs, menus, popups)
  are absent from the capture. Disabling restores normal capture.
- Introduced in commit: 98e4ba7381

### 43. Telegram/SourceFiles/window/window_main_menu.cpp
- 2026-12-22: Pass native button titles and destinations through
  Mod::MainMenu::Layout in setupMenu. Only this function constructs the
  session-specific actions and badges. Verify drag, grouping and custom labels
  after reopening, including Settings, Night Mode, News and Capture Guard.
- 2026-12-22: MainMenu::setupMenu delegates row visibility to mod/mainmenu.
  Telegram constructs the buttons and owns the night toggle here. Keep that
  toggle alive when hidden and preserve Wallet and News availability checks.
  Verify by hiding and restoring rows in Side Menu, reopening the menu and
  switching themes. Settings must remain accessible.
- Change: added include "mod/streamermode/mod_streamermode.h"; at the end of
  MainMenu::setupMenu(), right after the Night Mode toggle, calls
  Mod::StreamerMode::AddMainMenuToggle with the configured destination and title.
- Purpose: expose the Streamer Mode capture toggle directly in the left
  sidebar as a localized "Hide from stream" / "Скрыть в стриме" row
  (menuIconStealth) like AyuGram Ghost Mode, kept in sync with the Settings
  toggle through Mod::StreamerMode::CaptureBlurValue()/SetCaptureBlurEnabled.
- Verification: open the left main menu; below "Night mode" there is a
  localized "Hide from stream" / "Скрыть в стриме" row with an icon and
  switch; toggling it persists tdata/vibegram_streamer_capture and matches
  the "Hide windows from streams" switch in VibeGram Settings -> Streamer
  Mode.
- Later localization change: the sidebar row label is now "Capture Guard" /
  "Защита от захвата" (mod/localization only; the hook is unchanged).
- Introduced in commit: 283cd4b189

### 44. Telegram/SourceFiles/{boxes/peers/edit_contact_box.cpp, boxes/peers/edit_peer_usernames_list.cpp, boxes/peers/peer_short_info_box.cpp, history/view/history_view_contact_status.cpp, history/view/media/history_view_contact.cpp, info/profile/info_profile_actions.cpp, info/profile/info_profile_values.cpp, settings/sections/settings_main.cpp}
- Change: updated only the custom include paths from "mod/phonespoiler/…
  and mod/usernamespoiler/… to mod/streamermode/phonespoiler/… and
  mod/streamermode/usernamespoiler/… after moving both masking modules
  inside mod/streamermode/. No official logic changed.
- Purpose: keep phone and username spoilers grouped inside the Streamer Mode
  module directory instead of separate top-level module folders.
- Verification: build TelegramDev successfully and run the full mod test
  suite; open profiles/settings/shared contacts to confirm phone and username
  spoilers still hide/reveal as before.
- Introduced in commit: d7b0fe2ece

### 45. Telegram/SourceFiles/history/view/history_view_element.cpp
- Change: added include "mod/idlookup/mod_idlookup.h"; in
  Element::validateText() the non-service branch now copies
  _textItem->translatedTextWithLocalEntities() into a local variable, calls
  Mod::IdLookup::EnhanceTextEntities(text) and passes it to
  setTextWithLinks(text).
- Purpose: add blue clickable CustomUrl entities
  (internal:~vibegram~:user:<id>) to 5-11 digit numeric Telegram IDs in message
  text without touching server entities, skipping phones, existing links, code,
  mentions and other protected entities; an overlapping server Phone entity
  for the same exact span is replaced.
- Verification: send a message with a numeric ID and click it; the preview
  resolves via cache -> API -> ResolveUsername, while real phone numbers stay
  unlinked.
- Introduced in commit: 4a6a453cb1

### 46. Telegram/SourceFiles/history/view/media/history_view_media.cpp
- Change: added include "mod/idlookup/mod_idlookup.h"; Media::createCaption()
  now copies item->translatedTextWithLocalEntities(), calls
  Mod::IdLookup::EnhanceTextEntities(caption) and passes the copy to
  result.setMarkedText(...).
- Purpose: make the same clickable numeric IDs work in media captions.
- Verification: send a photo/video captioned with a numeric ID and click it.
- Introduced in commit: 4a6a453cb1

### 47. Telegram/SourceFiles/boxes/sticker_set_box.cpp
- Change: added include "mod/packowner/mod_pack_owner.h"; in
  StickerSetBox::updateButtons(), after fillSetCreatorFooter(raw), for
  Data::StickersType::Stickers and Data::StickersType::Emoji packs calls
  Mod::PackOwner::AddMenuActions(raw, _session, _inner->setId(), _show).
- Purpose: append "Владелец"/"Pack Owner" and (when VibeGram "Show dialog ID"
  is not Hidden) "Копировать ID"/"Copy ID" to the three-dot pack menu. Owner
  action decodes the owner user ID from the pack ID with corrected
  getUserIdFromPackId bit rules, resolves cache -> GET /api/v1/user/{id} ->
  contacts.ResolveUsername with peer-ID verification, opens the profile on a
  match, and on failure copies the owner ID with the "ID скопирован в буфер
  обмена." toast; Copy ID copies the pack set ID with the same toast.
- Verification: open an emoji or sticker pack, click three dots; both items
  appear and behave as described; masks do not get the items.
- Introduced in commit: 4a6a453cb1 (sticker/emoji type guard in 4abef4319c)

### 48. Telegram/SourceFiles/data/data_session.cpp
- Change: added include "mod/msghistory/mod_msg_history.h"; in
  Session::updateEditedMessage() the regular-message branch calls
  Mod::MessageHistory::BeforeEdit(existing, data) before applyEdition();
  BeforeEdit() snapshots the old version only when text/entities or edit date
  actually changed or edit date is unavailable, and skips pending local
  edits/handled edit dates so the already shown version is not stored again;
  in Session::checkTTLs() expired TTL entries are erased and expired items are
  filtered through Mod::MessageHistory::KeepDeletedMessage() before destroy;
  Session::processMessagesDeleted() and
  Session::processNonChannelMessagesDeleted() filter toDestroy through the
  same hook before notify/destroy.
- Purpose: save the previous version before an edit is applied, save and keep
  deleted/deleted-by-TTL messages in place when saving is enabled, and let the
  module skip new saves when its toggle is off.
- Verification: edit and delete messages with Settings toggles on/off; inspect
  tdata/vibedata.db and tdata/vibedata_files, toggle off/on and reopen history.
- Introduced in commit: 68d64c3de1 (dedupe fixes: c4f4df2373)

### 49. Telegram/SourceFiles/history/view/history_view_bottom_info.h, history_view_bottom_info.cpp
- Change: added BottomInfo::Data::Flag::CustomDeleted; included
  "mod/msghistory/mod_msg_history.h"; BottomInfoDataFromMessage() sets the
  flag from ShouldShowDeletedMarker(item) and only exposes Flag::Edited when
  ShouldShowEditedMarker(item) is true; layoutDateText() inserts the module's
  deleted/edited marks (AyuGram-style text or icons from mod/msghistory/
  mod_msg_history_icons.cpp) into the bottom-info text.
- Purpose: show trash/edited markers with the configured icons/marks, hide
  them when the corresponding module toggle is off, and keep deleted-message
  styling in HistoryView's normal bottom-info layout.
- Verification: edit/delete a message in chat; check the bottom-right marker;
  switch Replace with Icons and the mark rows in VibeGram Settings.
- Introduced in commit: 68d64c3de1

### 50. Telegram/SourceFiles/history/view/history_view_message.cpp, history_view_service_message.cpp
- Change: included "mod/msghistory/mod_msg_history.h"; at the start of
  Message::draw() and Service::draw() skip HiddenInline(data()) and wrap the
  whole paint in DeletedOpacity(data()) via a QPainter opacity guard.
- Purpose: hide deleted items when saving/showing deleted messages is off and
  apply the optional translucent style to deleted regular/service messages.
- Verification: delete a message with Save Deleted on/off and Translucent
  Deleted on/off in chat.
- Introduced in commit: 68d64c3de1

### 51. Telegram/SourceFiles/history/view/history_view_element.cpp
- Change: included "mod/msghistory/mod_msg_history.h"; Element::isHidden()
  now also returns HiddenInline(data()).
- Purpose: keep layout/date/attachment code aware of hidden deleted items.
- Verification: toggle Save Deleted Messages off and on while a deleted message
  is in the open chat.
- Introduced in commit: 68d64c3de1

### 52. Telegram/SourceFiles/history/view/history_view_context_menu.cpp
- Change: included "mod/msghistory/mod_msg_history.h" and
  "mod/localization/mod_localization.h"; at the start of AddMessageActions()
  (before AddPostLinkAction/AddForwardAction/AddDeleteAction/
  AddSelectionAction, matching AyuGram's position after Reply/Pin/Copy) call
  Mod::MessageHistory::AddContextActions(menu, request.item,
  list->controller()) when request.item is set. AddSelectRestrictionAction()
  now also triggers when Mod::MessageHistory::IsDeleted(item) is true and in
  that case shows the AyuGram-style non-clickable block with
  Mod::Localization::Tr(String::UnforwardableContextMenuText)
  ("Обычная пересылка запрещена." / "Plain forwarding is not allowed.");
  non-deleted restrictions keep the stock localized noforwards text.
- Purpose: add the localized "История"/"History" action with AyuGram's
  clipboard-style icon, only when a previous version exists and saving edits
  is enabled; show the AyuGram "Обычная пересылка запрещена." restriction block
  for deleted/saved deleted messages in the message context menu.
- Verification: right-click an edited message; History sits after Copy and
  before Forward/Delete and opens the edits screen; unedited messages have no
  History item. Right-click a kept deleted message in chat and a deleted item
  in the "Удалённые сообщения" screen; the non-clickable restriction block
  appears at the bottom (also in mod/msghistory/history_inner.cpp's
  showContextMenu() for the deleted-messages view, which calls
  HistoryView::AddSelectRestrictionAction() after AddEmojiPacksAction(); the
  edit-history view intentionally uses AyuGram's simplified menu without the
  extra reply/forward/delete/select/emoji/restriction actions).
- Introduced in commit: 68d64c3de1 (edit-history menu and revision list:
  c4f4df2373)

### 53. Telegram/SourceFiles/window/window_peer_menu.cpp
- Change: included "mod/msghistory/mod_msg_history.h"; FillDialogsEntryMenu()
  now calls Mod::MessageHistory::AddPeerMenuActions(controller, peer, topicId,
  callback) for Dialogs::EntryState::Section::History.
- Purpose: add "Удалённые"/"Deleted" and "Очистить удалённые"/"Clear Deleted"
  to the chat three-dot menu, gated by Save Deleted Messages and the bot
  dialog rule.
- Verification: open the chat three-dot menu with deleted saving on; both
  actions appear; Deleted opens the saved deleted list, Clear Deleted asks for
  confirmation and clears the list.
- Introduced in commit: 68d64c3de1

### 54. Telegram/SourceFiles/api/api_sending.cpp
- Change: included "mod/msghistory/mod_msg_history.h"; in
  AddConfirmedLocalPlaceholder() before local.itemToEdit->applyEdition()
  call Mod::MessageHistory::BeforeLocalEdit(local.itemToEdit).
- Purpose: snapshot the previous version before the local media-edit
  placeholder replaces the message, and mark that local edit so the server
  echo does not save the already shown new version as another revision.
- Verification: edit a media message's media/caption; open History; only the
  previous saved version is listed (the current version shown in chat is not
  duplicated).
- Introduced in commit: c4f4df2373

### 55. Telegram/SourceFiles/main/main_session.cpp
- Date: 2026-12-21
- Change: included "mod/auth/mod_auth.h"; added Mod::Auth::Start(this); at the
  end of Main::Session::Session() constructor.
- Purpose: start background per-device VibeGram API authorization after the
  session is constructed; all logic lives in mod/auth/.
- Verification: launch TelegramDev.exe; tdata/vibegram.db gets config
  auth.device_id and an auth_tokens row, and API lookups use Bearer +
  X-Device-Id. `git diff -- Telegram/SourceFiles/main/main_session.cpp` contains
  only the include and the single Start call.
- Introduced in commit: desktop auth/storage/blobs commit (2026-12-21)

### 56. Telegram/SourceFiles/platform/win/tray_win.cpp
- 2026-12-22: Tray::updateIcon explicitly selects Mod::VibeGram::TrayPlane
  inside ImageIconWithCounter. This private Windows renderer owns the taskbar
  theme and unread overlays and is shared with window icons. Verify a pink
  plane on dark taskbars, berry on light, dot or counter when unread, and
  unchanged window icons.

### 57. Telegram/SourceFiles/tray.cpp
- 2026-12-22: included "mod/vibegram/mod_tray_icon.h"; Core::TrayIconToolTip()
  returns Mod::VibeGram::TrayToolTip(Core::App().unreadBadge()).
- Purpose: show "Furrygram Desktop" (with the unread counter in parentheses
  when non-zero) in the system tray tooltip instead of "Telegram Desktop";
  the string lives in mod/ and AppName stays unchanged for updater, paths and
  notifications.
- Verification: hover the Windows tray icon with and without unread messages.
- Introduced in commit: desktop tray tooltip commit (2026-12-22)

### 58. Telegram/SourceFiles/tray.cpp
- 2026-12-22: included "mod/streamermode/mod_streamermode.h";
  Core::Tray::rebuildMenu() passes the open/minimize and quit labels through
  Mod::VibeGram::TrayMenuText() (replaces "Telegram" with "FurryGram") and
  calls Mod::StreamerMode::AddTrayToggle(_tray) before the quit action.
- Purpose: rename Telegram to FurryGram in the tray context menu and expose
  the existing Streamer Mode toggle (hide windows from streams) in the tray
  menu; the toggle label and action live in mod/ and stay in sync with the
  sidebar and Settings switches through CaptureBlurValue()/
  SetCaptureBlurEnabled().
- Verification: right-click the tray icon; the menu shows "Открыть FurryGram"
  / "Open FurryGram", "Включить Streamer Mode" / "Enable Streamer Mode", and
  "Закрыть FurryGram" / "Quit FurryGram"; toggling changes the label to
  "Отключить Streamer Mode" / "Disable Streamer Mode" and the sidebar/settings
  switch follows.
- Later localization change: the tray item is labeled "Включить/Отключить
  защиту от захвата" / "Enable/Disable Capture Guard" (mod/localization only;
  the hook is unchanged), matching the sidebar row for the same toggle.
- Introduced in commit: desktop tray menu commit (2026-12-22)

### 59. Telegram/SourceFiles/window/main_window.cpp
- 2026-12-22: MainWindow::updateTitle() uses Mod::VibeGram::WindowTitle()
  ("FurryGram") instead of the hardcoded "Telegram" fallback when the window
  title has no account/chat name; the unread counter suffix is unchanged.
- Purpose: show "FurryGram (N)" instead of "Telegram (N)" in the Windows
  taskbar thumbnail hover title and the native window title; the string lives
  in mod/vibegram.
- Verification: hover the taskbar icon of the main window with no chat open
  and with unread messages; the thumbnail title reads "FurryGram" with the
  counter in parentheses and matches the native window title.
- Introduced in commit: desktop window title commit (2026-12-22)

### 60. Telegram/SourceFiles/platform/win/integration_win.cpp
- 2026-12-22: included "mod/vibegram/mod_tray_icon.h";
  WindowsIntegration::refreshCustomJumpList() wraps the "Quit Telegram" task
  title (tr::lng_quit_from_tray) with Mod::VibeGram::TrayMenuText(), so the
  Windows taskbar jump list task reads "Закрыть FurryGram" / "Quit FurryGram".
- Purpose: rename Telegram to FurryGram in the taskbar right-click menu; the
  window entry below "Tasks" uses MainWindow::updateTitle() and shows
  "FurryGram" through entry 59.
- Verification: right-click the running client's taskbar button; the task is
  "Закрыть FurryGram" / "Quit FurryGram" and the window entry is "FurryGram".
- Introduced in commit: desktop taskbar menu commit (2026-12-22)

### 61. Telegram/SourceFiles/platform/win/windows_app_user_model_id.cpp
- 2026-12-22: included "mod/vibegram/mod_vibegram.h";
  AppUserModelId::ValidateShortcut() removes the legacy Start Menu shortcut
  "Telegram.lnk" when it validates against this executable, and uses
  Mod::VibeGram::AppShortcutFileName() ("FurryGram.lnk") for the new shortcut;
  CleanupShortcut() removes the same branded shortcut name.
- Purpose: Windows reads the taskbar/jump list application name and icon for
  the explicit AppUserModelID from the Start Menu shortcut, not from the window
  title; naming it "FurryGram.lnk" changes the taskbar context menu entry from
  "Telegram" to "FurryGram".
- Verification: launch Dev, check that
  %APPDATA%\Microsoft\Windows\Start Menu\Programs\FurryGram.lnk exists and
  Telegram.lnk is gone; right-click the taskbar icon and confirm the entry is
  "FurryGram".
- Introduced in commit: desktop taskbar shortcut commit (2026-12-22)

### 62. Telegram/SourceFiles/tray.cpp
- 2026-12-22: included "mod/vibegram/mod_vibegram.h"; Tray::create() calls
  Mod::VibeGram::EnsureAppShortcut() before rebuildMenu().
- Purpose: validate/create the branded Start Menu shortcut on every startup
  even when native notifications are not initialized; EnsureAppShortcut()
  delegates to AppUserModelId::ValidateShortcut() on Windows (no-op elsewhere).
- Verification: launch Dev; FurryGram.lnk appears in the Start Menu Programs
  folder, Telegram.lnk disappears, and the taskbar context menu uses FurryGram.
- Introduced in commit: desktop taskbar shortcut ensure commit (2026-12-22)

### 63. User-visible branding pass via mod/brand/mod_brand.h
- 2026-12-22: centralized brand strings in `mod/brand/mod_brand.h/.cpp`
  (`Mod::Brand::Name/DesktopName/Tooltip/ReplaceLegacyName/ShortcutFileName/
  EnsureAppShortcut`); hooks from entries 57-62 now call this module instead of
  `Mod::VibeGram` tray/name helpers (the earlier entries record the original
  hook history).
- `Telegram/SourceFiles/tray.cpp`: tooltip, tray menu labels and
  `EnsureAppShortcut()` use `Mod::Brand`.
- `Telegram/SourceFiles/platform/win/tray_win.cpp`: balloon title uses
  `Mod::Brand::DesktopName()` and its text replaces legacy "Telegram" with
  `Mod::Brand::Name()`.
- `Telegram/SourceFiles/lang/lang_instance.cpp`: default values, reset values
  and parsed language-pack strings replace the exact legacy name
  "Telegram Desktop" with `Mod::Brand::DesktopName()`; service names such as
  Telegram API/Premium/Stars are untouched.
- `Telegram/SourceFiles/platform/win/integration_win.cpp`,
  `platform/win/windows_app_user_model_id.cpp`: jump-list task label and
  Start Menu shortcut name use `Mod::Brand`.
- `Telegram/SourceFiles/window/main_window.cpp`: fallback window title uses
  `Mod::Brand::Name()`.
- `Telegram/SourceFiles/boxes/about_box.cpp`: About box title and alpha-link
  notice use `Mod::Brand::DesktopName()`.
- `Telegram/SourceFiles/window/notifications_manager.cpp` and
  `settings/sections/settings_notifications.cpp`: hidden-name notification
  title and notification preview title use `Mod::Brand::DesktopName()`.
- `Telegram/SourceFiles/media/system_media_controls_manager.cpp`: media
  controls application name uses `Mod::Brand::DesktopName()`.
- `Telegram/SourceFiles/api/api_authorizations.cpp`: current desktop session
  label uses `Mod::Brand::DesktopName()`; other desktop sessions keep the
  upstream label.
- `Telegram/SourceFiles/window/window_restore_shell.cpp`,
  `window/window_saved_windows.cpp`: fallback restore-window titles use
  `Mod::Brand::Name()`.
- `Telegram/SourceFiles/platform/win/specific_win.cpp`: autostart and Send To
  shortcut descriptions use `Mod::Brand::Name()`.
- `Telegram/SourceFiles/core/application.cpp`: registered URL scheme display
  names use `Mod::Brand::DesktopName()`, tg protocol name uses brand name.
- `Telegram/SourceFiles/core/crash_report_window.cpp`: pre-launch fallback
  title, crash window labels and crash report dialog title use
  `Mod::Brand::Name()`/`DesktopName()`; report filename/extension and official
  download button stay untouched.
- `Telegram/Resources/winrc/Telegram.rc`: FileDescription and ProductName
  capitalization aligned to "FurryGram Desktop".
- Purpose: every user-visible application name comes from one brand module;
  internal identifiers (`AppName`, AppId, AppUserModelID, tdata paths, default
  download folder, Telegram service names) intentionally unchanged.
- Verification: build Dev; check About box title, notification preview title,
  tray menu/tooltip, window and taskbar titles, Devices current session label,
  media controls app name and URL-scheme descriptions; run mod tests.
- Introduced in commit: desktop brand module commit (2026-12-22)

## Custom code location

All custom implementation is outside the upstream source paths above:
- mod/accounts/ (account-limit logic, pure C++)
- mod/brand/ (single source of truth for user-visible FurryGram branding)
- mod/vibegram/ (VibeGram Settings UI module, SVG logo, qrc)
- mod/lastseen/ (RAM approximate last-seen tracker + Qt/tdesktop adapter)
- mod/streamermode/phonespoiler/ (phone number spoiler state, decorators, settings UI)
- mod/streamermode/usernamespoiler/ (username spoiler state, decorators, settings UI)
- mod/ttlmedia/ (self-destructing media viewing without server read, localized notes, save-menu enabling, Burn action)
- mod/updates/ (always-on blocking of the official Telegram Desktop updater)
- mod/ads/ (always-on hiding of ads in channels and bots, sponsored search channels, top-promoted/proxy sponsor channel and the News feed via Mod::Ads::Hidden())
- mod/buttoncopy/ (copy name/callback/link context actions for inline, URL/WebApp and rich message buttons; pure logic plus Qt adapter)
- mod/profileid/ (profile ID row with Hide / Telegram API / Bot API mode selector, spoiler and join-date calendar button; pure logic plus Qt adapter/UI)
- mod/localization/ (shared Russian/English string table for all custom modules; Russian for ru locales, English otherwise)
- mod/streamermode/ (Streamer Mode module: Windows-only capture hiding toggle excluding visible top-level Telegram process windows via display affinity, with no backdrop, localized sidebar "Capture Guard" / "Защита от захвата" toggle, plus nested phonespoiler and usernamespoiler masking submodules sharing masking_settings_ui for their full settings panel scaffold and masking_utils for HasSpoiler; isolated for easy rollback)
- mod/messagedetails/ (message context-menu info action and details box with IDs, dates, sender/forward/reply data, flags, media metadata, text summary and copy-all; pure logic plus Qt/tdesktop adapter)
- mod/idlookup/ (clickable numeric Telegram IDs in message text and media captions: pure digit scanner with phone/length filtering, entity enrichment in mod_idlookup_text.cpp, CustomUrl internal links, and preview popup with cached userpics)
- mod/userlookup/ (shared numeric user-ID resolver used by idlookup and packowner: local cache -> VibeGram API -> contacts.ResolveUsername with strict peer-ID verification; pure URL/matching helpers plus Qt/network adapter; API registered date currently ignored)
- mod/packowner/ (sticker/emoji pack menu Owner and Copy ID actions; corrected owner-ID decoding from pack ID, shared userlookup resolution with copy-ID fallback and toast, gated Copy ID; pure logic plus Qt adapter)
- mod/auth/ (desktop per-device API authorization: MTProto resolve mmbasebot + RequestWebView tgWebAppData, POST /api/v1/auth/, 7-day token, 3s/5s retries, auth status text; DPAPI-encrypted token blob and device id stored in tdata/vibegram.db)
- mod/storage/ (central SQLite database tdata/vibegram.db: schema/meta, config KV for all custom settings, auth_tokens table, legacy file/auth/INI migration helpers; bundled tdsqlite via mod_sqlite)
- `mod/ORIGINAL_CHANGES.md` records official-file hooks; `mod/msghistory`
  stores media blobs content-addressed in `deleted_blobs` next to the
  executable and keeps `media_files` only as `relative_path -> blob_hash, size`.
- mod/msghistorycleanup/ (separate cleanup module for saved message history: pure logic for category usage/file attribution/deletion plans and tests, Android-style Storage Usage section with category/file selection and confirmation; storage removal/compaction stays delegated to Mod::MessageHistory::Store, Compact runs SQLite VACUUM)
- mod/tests/ (standalone account, lastseen, phone-spoiler, username-spoiler, ttlmedia, button-copy, profile-id, message-details, id-lookup, user-lookup, pack-owner, auth, storage and message-history tests)
- mod/CMakeLists.txt, mod/README.md

Re-check this file whenever an official file is touched or a hook is removed.
