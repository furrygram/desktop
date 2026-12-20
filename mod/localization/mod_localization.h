/*
This file is part of a custom tdesktop modification.
It is kept outside the official Telegram source tree.
*/
#pragma once

#include <QtCore/QString>

#include <string_view>

namespace Mod::Localization {

enum class Language {
	English,
	Russian,
};

struct Translation {
	const char16_t *russian;
	const char16_t *english;
};

extern const Translation kTranslations[];

enum class String {
	VibeGramSettingsEntry,
	VibeGramDescription,
	Categories,
	ApproximateLastSeen,
	Links,
	Soon,
	LinkChannel,
	LinkChats,
	LinkTranslate,
	LinkDocumentation,
	LinksNotConfigured,
	HidePhoneNumbers,
	MyPhoneNumber,
	OtherUsersPhoneNumbers,
	SharedContacts,
	HideUsernames,
	MyUsername,
	OtherUsersUsernames,
	ShowDialogId,
	ModeHidden,
	TelegramApi,
	BotApi,
	Spoiler,
	CopyId,
	IdCopiedToast,
	JoinDateButton,
	JoinDateChannel,
	JoinDateGroup,
	JoinDateCreated,
	Burn,
	OncePhotoNote,
	OnceVideoNote,
	ExpiringVideoNote,
	ExpiringVoiceNote,
	CopyName,
	CopyCallback,
	PeerSavedMessages,
	PeerBot,
	PeerUser,
	PeerSupergroup,
	PeerChannel,
	PeerGroup,
	DocSticker,
	DocVideoMessage,
	DocVoiceMessage,
	DocGif,
	DocVideo,
	DocAudio,
	DocAudioFile,
	DocImage,
	DocDocument,
	MediaPhoto,
	MediaPoll,
	MediaTodoList,
	MediaWebPage,
	MediaLocation,
	MediaContact,
	MediaCall,
	MediaGame,
	MediaInvoice,
	MediaGift,
	MediaGiveaway,
	MediaStory,
	MediaWallpaper,
	MediaGeneric,
	SectionGeneral,
	FieldMessageId,
	FieldFullId,
	FieldChat,
	FieldChatType,
	FieldChatIdTelegram,
	FieldChatIdBot,
	FieldPeerIdRaw,
	FieldSender,
	FieldSenderId,
	FieldAuthor,
	FieldViaBot,
	FieldDate,
	FieldEdited,
	HiddenSender,
	FieldForwardedFrom,
	FieldOriginalDate,
	FieldOriginalId,
	FieldReplyTo,
	FieldTopic,
	FieldDirection,
	ValueOutgoing,
	ValueIncoming,
	ValueService,
	ValueEphemeral,
	ValueRegular,
	ValueLocal,
	FieldMessageKind,
	FlagPinned,
	FlagSilent,
	FlagScheduled,
	FlagPost,
	FlagEphemeral,
	FlagSpoiler,
	FieldFlags,
	FieldViews,
	FieldReplies,
	FieldLink,
	FieldExpires,
	FieldMediaTtl,
	FieldInlineButtons,
	FieldMediaKind,
	FieldPhotoId,
	FieldDimensions,
	FieldFileSize,
	FieldDocumentId,
	FieldFileName,
	FieldMime,
	FieldResolution,
	FieldDuration,
	FieldUrl,
	FieldTitle,
	FieldName,
	FieldPhone,
	SectionMedia,
	FieldLength,
	CharsSuffix,
	FieldEntities,
	FieldText,
	SectionContent,
	MessageInfoTitle,
	CopyAll,
	CopiedToast,

	Count,
};

[[nodiscard]] const Translation &TranslationFor(String id);
[[nodiscard]] Language ResolveLanguage(std::string_view languageId);
[[nodiscard]] bool Russian();
[[nodiscard]] QString Tr(String id);

} // namespace Mod::Localization
