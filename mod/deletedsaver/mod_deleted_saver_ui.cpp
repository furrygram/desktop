/*
This file is part of a custom tdesktop modification.
It is kept outside the official Telegram source tree.
*/
#include "mod/deletedsaver/mod_deleted_saver_ui.h"

#include "mod/deletedsaver/mod_deleted_saver.h"
#include "mod/localization/mod_localization.h"
#include "mod/msghistory/mod_msg_history.h"

#include "boxes/peer_list_box.h"
#include "boxes/peer_list_controllers.h"
#include "data/data_peer.h"
#include "data/data_session.h"
#include "data/data_user.h"
#include "history/history.h"
#include "lang/lang_keys.h"
#include "main/main_session.h"
#include "settings/settings_builder.h"
#include "settings/settings_common.h"
#include "settings/settings_common_session.h"
#include "ui/ui_utility.h"
#include "ui/vertical_list.h"
#include "ui/widgets/buttons.h"
#include "ui/widgets/checkbox.h"
#include "ui/wrap/slide_wrap.h"
#include "ui/wrap/vertical_layout.h"
#include "window/window_session_controller.h"

#include "styles/style_boxes.h"
#include "styles/style_layers.h"
#include "styles/style_menu_icons.h"
#include "styles/style_settings.h"

#include <QtCore/QEvent>
#include <QtGui/QCursor>

#include <algorithm>
#include <array>
#include <memory>
#include <optional>
#include <vector>

namespace Mod::DeletedSaver {
namespace {

using namespace ::Settings;
using namespace Logic;

class SeparatedToggleHover final : public QObject {
public:
	SeparatedToggleHover(
		not_null<Ui::SettingsButton*> row,
		not_null<Ui::SettingsButton*> toggle)
	: QObject(row.get())
	, _row(row.get())
	, _toggle(toggle.get()) {
		_row->installEventFilter(this);
		_toggle->installEventFilter(this);
	}

protected:
	bool eventFilter(QObject *watched, QEvent *event) override {
		const auto type = event->type();
		if (type != QEvent::Enter && type != QEvent::Leave) {
			return QObject::eventFilter(watched, event);
		}
		const auto inside = _row->rect().contains(
			_row->mapFromGlobal(QCursor::pos()))
			&& _row->window()->isActiveWindow();
		setOver(inside);
		return inside && type == QEvent::Leave;
	}

private:
	void setOver(bool over) {
		_row->setSynteticOver(over);
		_toggle->setSynteticOver(over);
	}

	Ui::SettingsButton *_row = nullptr;
	Ui::SettingsButton *_toggle = nullptr;
};

constexpr auto kSources = std::array{
	Source::Private,
	Source::Bots,
	Source::Groups,
	Source::Channels,
};

constexpr auto kFileTypes = std::array{
	FileType::Photos,
	FileType::Videos,
	FileType::Voice,
	FileType::Gif,
	FileType::Files,
	FileType::Audio,
	FileType::Stickers,
};

[[nodiscard]] const style::icon *SourceIcon(Source source) {
	switch (source) {
	case Source::Private: return &st::menuIconProfile;
	case Source::Bots: return &st::menuIconBot;
	case Source::Groups: return &st::menuIconGroups;
	case Source::Channels: return &st::menuIconChannel;
	}
	return &st::menuIconChats;
}

[[nodiscard]] QString MainRowId(Source source) {
	switch (source) {
	case Source::Private: return u"vibegram/deleted_files_private"_q;
	case Source::Bots: return u"vibegram/deleted_files_bots"_q;
	case Source::Groups: return u"vibegram/deleted_files_groups"_q;
	case Source::Channels: return u"vibegram/deleted_files_channels"_q;
	}
	return {};
}

class ExceptionsPickerController final : public ChatsListBoxController {
public:
	ExceptionsPickerController(
		not_null<Main::Session*> session,
		Source source,
		std::uint64_t accountId,
		std::vector<PeerKey> selected)
	: ChatsListBoxController(session)
	, _session(session)
	, _source(source)
	, _accountId(accountId)
	, _selected(std::move(selected)) {
	}

	Main::Session &session() const override {
		return *_session;
	}

	void rowClicked(not_null<PeerListRow*> row) override {
		delegate()->peerListSetRowChecked(row, !row->checked());
	}

protected:
	void prepareViewHook() override {
		auto peers = std::vector<not_null<PeerData*>>();
		for (const auto &key : _selected) {
			if (key.accountId != _accountId) {
				continue;
			}
			if (const auto peer = _session->data().peerLoaded(
					PeerId(PeerIdHelper{ key.peerId }))) {
				peers.push_back(peer);
			}
		}
		delegate()->peerListAddSelectedPeers(peers);
	}

	std::unique_ptr<Row> createRow(not_null<History*> history) override {
		if (!PeerMatchesSource(_source, history->peer)) {
			return nullptr;
		}
		return std::make_unique<Row>(history);
	}

private:
	const not_null<Main::Session*> _session;
	const Source _source;
	const std::uint64_t _accountId;
	const std::vector<PeerKey> _selected;
};

void RebuildExceptionRows(
		not_null<Ui::VerticalLayout*> list,
		not_null<Window::SessionController*> controller,
		Source source,
		SourceMode listFor) {
	list->clear();
	const auto accountId = Mod::MessageHistory::AccountId(
		&controller->session());
	const auto rules = GetRules();
	const auto &rule = RuleFor(rules, source);
	const auto &values = (listFor == SourceMode::All)
		? rule.excluded
		: rule.included;
	struct Entry {
		QString name;
		PeerKey key;
	};
	auto entries = std::vector<Entry>();
	for (const auto &key : values) {
		if (key.accountId != accountId) {
			continue;
		}
		if (const auto peer = controller->session().data().peerLoaded(
				PeerId(PeerIdHelper{ key.peerId }))) {
			entries.push_back(Entry{ peer->name(), key });
		} else {
			entries.push_back(Entry{
				InaccessibleChatLabel()
					+ u" "_q
					+ QString::number(key.peerId),
				key,
			});
		}
	}
	std::sort(
		entries.begin(),
		entries.end(),
		[](const Entry &a, const Entry &b) {
			return a.name.localeAwareCompare(b.name) < 0;
		});
	for (const auto &entry : entries) {
		const auto button = ::Settings::AddButtonWithLabel(
			list,
			rpl::single(entry.name),
			rpl::single(RemoveExceptionLabel()),
			st::settingsButtonNoIcon);
		const auto key = entry.key;
		button->setClickedCallback([=] {
			RemoveException(source, listFor, key);
		});
	}
}

void ShowExceptionPicker(
		not_null<Window::SessionController*> controller,
		Source source,
		SourceMode listFor) {
	const auto session = &controller->session();
	const auto accountId = Mod::MessageHistory::AccountId(session);
	auto selected = ExceptionsFor(source, listFor, accountId);
	auto picker = std::make_unique<ExceptionsPickerController>(
		session,
		source,
		accountId,
		std::move(selected));
	auto initBox = [=](not_null<PeerListBox*> box) {
		box->setTitle(rpl::single(listFor == SourceMode::All
			? ExcludedBoxTitle(source)
			: IncludedBoxTitle(source)));
		box->addButton(tr::lng_settings_save(), [=] {
			auto peers = box->collectSelectedRows();
			auto keys = std::vector<PeerKey>();
			keys.reserve(peers.size());
			for (const auto &peer : peers) {
				keys.push_back(PeerKey{ accountId, peer->id.value });
			}
			SaveExceptions(source, listFor, std::move(keys));
			box->closeBox();
		});
		box->addButton(tr::lng_cancel(), [box] {
			box->closeBox();
		});
	};
	controller->show(
		Box<PeerListBox>(std::move(picker), std::move(initBox)));
}

void BuildModeBlock(
		not_null<Ui::VerticalLayout*> parent,
		not_null<Window::SessionController*> controller,
		Source source,
		SourceMode listFor) {
	const auto action = ::Settings::AddButtonWithLabel(
		parent,
		rpl::single(listFor == SourceMode::All
			? ExcludeActionTitle()
			: IncludeActionTitle()),
		rpl::single(AddExceptionLabel()),
		st::settingsButtonNoIcon);
	action->setClickedCallback([=] {
		ShowExceptionPicker(controller, source, listFor);
	});

	const auto list = parent->add(
		object_ptr<Ui::VerticalLayout>(parent));
	const auto showList = [=] {
		Ui::PostponeCall(list, [=] {
			RebuildExceptionRows(list, controller, source, listFor);
		});
	};
	RulesValue() | rpl::on_next([=](const Rules &) {
		showList();
	}, list->lifetime());
	RebuildExceptionRows(list, controller, source, listFor);
}

void BuildSourceContent(
		not_null<Ui::VerticalLayout*> content,
		not_null<Window::SessionController*> controller,
		Source source) {
	Ui::AddSkip(content);
	if (!RuleFor(GetRules(), source).enabled) {
		Ui::AddDividerText(
			content,
			rpl::single(SourceDisabledStatus(source)));
	}

	Ui::AddSubsectionTitle(
		content,
		rpl::single(FileTypesSectionTitle()));
	for (const auto type : kFileTypes) {
		const auto button = content->add(
			object_ptr<Ui::SettingsButton>(
				content,
				rpl::single(FileTypeTitle(type)),
				st::settingsButtonNoIcon));
		button->toggleOn(RulesValue() | rpl::map([=](const Rules &rules) {
			return RuleFor(rules, source).types[FileTypeIndex(type)];
		}));
		button->toggledChanges() | rpl::filter([=](bool value) {
			return RuleFor(GetRules(), source).types[FileTypeIndex(type)]
				!= value;
		}) | rpl::on_next([=](bool value) {
			SetFileType(source, type, value);
		}, button->lifetime());
	}

	Ui::AddSkip(content);
	Ui::AddSubsectionTitle(
		content,
		rpl::single(SourceHeading(source)));

	const auto group = std::make_shared<Ui::RadioenumGroup<SourceMode>>(
		RuleFor(GetRules(), source).mode);
	group->setChangedCallback([=](SourceMode mode) {
		if (RuleFor(GetRules(), source).mode != mode) {
			SetSourceMode(source, mode);
		}
	});
	const auto addOption = [&](SourceMode mode, const QString &title) {
		content->add(
			object_ptr<Ui::Radioenum<SourceMode>>(
				content,
				group,
				mode,
				title,
				st::settingsSendType),
			st::settingsSendTypePadding);
	};
	addOption(SourceMode::All, ModeAllTitle());
	addOption(SourceMode::None, ModeNoneTitle());

	Ui::AddSkip(
		content,
		st::defaultVerticalListSkip + st::settingsPrivacySkipTop);
	Ui::AddDivider(content);
	Ui::AddSubsectionTitle(
		content,
		rpl::single(ExceptionsSectionTitle()));

	auto modeValue = RulesValue() | rpl::map([=](const Rules &rules) {
		return RuleFor(rules, source).mode;
	});

	const auto allWrap = content->add(
		object_ptr<Ui::SlideWrap<Ui::VerticalLayout>>(
			content,
			object_ptr<Ui::VerticalLayout>(content)));
	allWrap->toggleOn(
		rpl::duplicate(modeValue) | rpl::map([](SourceMode mode) {
			return mode == SourceMode::All;
		}));
	BuildModeBlock(allWrap->entity(), controller, source, SourceMode::All);

	const auto noneWrap = content->add(
		object_ptr<Ui::SlideWrap<Ui::VerticalLayout>>(
			content,
			object_ptr<Ui::VerticalLayout>(content)));
	noneWrap->toggleOn(
		std::move(modeValue) | rpl::map([](SourceMode mode) {
			return mode == SourceMode::None;
		}));
	BuildModeBlock(noneWrap->entity(), controller, source, SourceMode::None);
	Ui::AddSkip(content);
}

template <Source SourceValue>
class DeletedSaverSection final
	: public ::Settings::Section<DeletedSaverSection<SourceValue>> {
public:
	DeletedSaverSection(
		QWidget *parent,
		not_null<Window::SessionController*> controller)
	: ::Settings::Section<DeletedSaverSection<SourceValue>>(parent, controller) {
		setupContent();
	}

	[[nodiscard]] rpl::producer<QString> title() override {
		return rpl::single(SourceTitle(SourceValue));
	}

private:
	void setupContent() {
		const auto content = Ui::CreateChild<Ui::VerticalLayout>(this);
		BuildSourceContent(content, this->controller(), SourceValue);
		Ui::ResizeFitChild(this, content);
	}
};

[[nodiscard]] ::Settings::Type SourceSectionId(Source source) {
	switch (source) {
	case Source::Private:
		return DeletedSaverSection<Source::Private>::Id();
	case Source::Bots:
		return DeletedSaverSection<Source::Bots>::Id();
	case Source::Groups:
		return DeletedSaverSection<Source::Groups>::Id();
	case Source::Channels:
		return DeletedSaverSection<Source::Channels>::Id();
	}
	return {};
}

} // namespace

void AddSettings(::Settings::Builder::SectionBuilder &builder) {
	const auto show = builder.showOther();
	builder.addSkip();
	builder.addSubsectionTitle({
		.id = u"vibegram/msghistory_deleted_files"_q,
		.title = rpl::single(DeletedFilesSectionTitle()),
		.keywords = {
			u"deleted"_q,
			u"files"_q,
			u"media"_q,
			u"history"_q,
			u"save"_q,
			u"vibegram"_q,
		},
	});
	builder.addSkip();

	for (const auto source : kSources) {
		const auto row = builder.addButton({
			.id = MainRowId(source),
			.title = rpl::single(SourceTitle(source)),
			.icon = { SourceIcon(source) },
			.onClick = [show, source] {
				if (show) {
					show(SourceSectionId(source));
				}
			},
			.keywords = {
				u"deleted"_q,
				u"files"_q,
				u"history"_q,
				u"vibegram"_q,
			},
		});
		if (!row) {
			continue;
		}
		const auto [toggle, checkView] = ::Settings::AddSeparatedToggle(
			row,
			st::settingsButton,
			RuleFor(GetRules(), source).enabled);
		new SeparatedToggleHover(row, toggle);
		RulesValue() | rpl::map([=](const Rules &rules) {
			return RuleFor(rules, source).enabled;
		}) | rpl::on_next([=](bool enabled) {
			checkView->setChecked(enabled, anim::type::normal);
		}, row->lifetime());
		toggle->clicks() | rpl::on_next([=] {
			SetSourceEnabled(source, !checkView->checked());
		}, toggle->lifetime());
	}
	builder.addSkip();
	builder.addDivider();
}

} // namespace Mod::DeletedSaver
