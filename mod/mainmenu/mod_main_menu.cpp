#include "mod/mainmenu/mod_main_menu.h"

#include "mod/localization/mod_localization.h"
#include "mod/storage/mod_storage_qt.h"
#include "mod/streamermode/mod_streamermode.h"

#include "lang/lang_keys.h"
#include "settings/settings_builder.h"
#include "settings/settings_common.h"
#include "ui/widgets/buttons.h"
#include "ui/wrap/slide_wrap.h"
#include "ui/wrap/vertical_layout.h"
#include "styles/style_menu_icons.h"
#include "styles/style_settings.h"
#include "styles/style_window.h"

#include <QtCore/QJsonArray>
#include <QtCore/QJsonDocument>
#include <QtCore/QJsonObject>
#include <QtCore/QSet>
#include <QtGui/QDropEvent>
#include <QtWidgets/QHBoxLayout>
#include <QtWidgets/QPushButton>
#include <QtWidgets/QTreeWidget>

namespace Mod::MainMenu {
namespace {

using Localization::String;
using Localization::Tr;
using Item = QTreeWidgetItem;

const auto kLayout = u"mainmenu.layout.v1"_q;

struct Row {
	QString id;
	QString name;
	bool visible = true;
	std::vector<Row> children;
};

QString Clean(QString name) {
	return name.simplified().left(40).trimmed();
}

auto Defaults() {
	return std::vector<std::pair<QString, QString>>{
		{ QString::fromUtf16(kProfile), tr::lng_menu_my_profile(tr::now) },
		{ QString::fromUtf16(kGroup), tr::lng_create_group_title(tr::now) },
		{ QString::fromUtf16(kChannel), tr::lng_create_channel_title(tr::now) },
		{ QString::fromUtf16(kContacts), tr::lng_menu_contacts(tr::now) },
		{ QString::fromUtf16(kCalls), tr::lng_menu_calls(tr::now) },
		{ QString::fromUtf16(kSaved), tr::lng_saved_messages(tr::now) },
		{ QString::fromUtf16(kWallet), tr::lng_wallet_menu(tr::now) },
		{ QString::fromUtf16(kNews), tr::lng_menu_news(tr::now) },
		{ QString::fromUtf16(kSettings), tr::lng_menu_settings(tr::now) },
		{ QString::fromUtf16(kNight), tr::lng_menu_night_mode(tr::now) },
		{ QString::fromUtf16(kCapture), Tr(String::MainMenuHideFromStreamTitle) },
	};
}

std::vector<Row> Load(bool reset = false) {
	const auto data = reset ? QString() : Storage::ConfigString(kLayout);
	const auto defaults = Defaults();
	auto remaining = QSet<QString>();
	for (const auto &[id, title] : defaults) {
		remaining.insert(id);
	}
	auto rows = std::vector<Row>();
	const auto button = [&](QJsonObject obj, std::vector<Row> &to) {
		const auto id = obj.value(u"id"_q).toString();
		if ((id == kSettings && &to != &rows) || !remaining.remove(id)) {
			return;
		}
		to.push_back({
			id,
			Clean(obj.value(u"name"_q).toString()),
			id == kSettings || obj.value(u"visible"_q).toBool(true),
		});
	};
	for (const auto value : QJsonDocument::fromJson(data.toUtf8()).array()) {
		const auto obj = value.toObject();
		const auto items = obj.value(u"items"_q);
		if (!items.isArray()) {
			button(obj, rows);
			continue;
		}
		auto folder = Row{ {}, Clean(obj.value(u"name"_q).toString()) };
		if (folder.name.isEmpty()) {
			folder.name = Tr(String::MainMenuFolder);
		}
		for (const auto child : items.toArray()) {
			button(child.toObject(), folder.children);
		}
		rows.push_back(std::move(folder));
	}
	for (const auto &[id, title] : defaults) {
		if (remaining.contains(id)) {
			rows.push_back({ id, {}, reset || !data.isEmpty()
				|| id == kSettings
				|| Storage::ConfigBool(u"mainmenu.visible."_q + id, true) });
		}
	}
	return rows;
}

QString Id(Item *item) {
	return item->data(0, Qt::UserRole).toString();
}

QJsonArray Serialize(Item *parent) {
	auto result = QJsonArray();
	for (auto i = 0; i < parent->childCount(); ++i) {
		const auto item = parent->child(i);
		const auto id = Id(item);
		auto obj = QJsonObject();
		if (id.isEmpty()) {
			obj.insert(u"items"_q, Serialize(item));
		} else {
			obj.insert(u"id"_q, id);
			obj.insert(u"visible"_q, id == kSettings
				|| item->checkState(0) == Qt::Checked);
		}
		if (id.isEmpty() || item->text(0) != item->toolTip(0)) {
			obj.insert(u"name"_q, item->text(0));
		}
		result.append(obj);
	}
	return result;
}

class Tree final : public QTreeWidget {
public:
	explicit Tree(QWidget *parent) : QTreeWidget(parent) {
		setHeaderHidden(true);
		setExpandsOnDoubleClick(false);
		setDragDropMode(InternalMove);
		setDefaultDropAction(Qt::MoveAction);
		setEditTriggers(DoubleClicked | EditKeyPressed);
		setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
		setAutoExpandDelay(450);
		for (const auto &[id, title] : Defaults()) {
			_labels.insert(id, title);
		}
		populate(false);
		connect(this, &QTreeWidget::itemChanged, this, [=](Item *item) {
			const auto text = Clean(item->text(0));
			{
				const auto blocker = QSignalBlocker(this);
				item->setText(0, text.isEmpty() ? item->toolTip(0) : text);
			}
			save();
		});
	}

	void populate(bool reset) {
		const auto blocker = QSignalBlocker(this);
		clear();
		for (const auto &row : Load(reset)) {
			add(invisibleRootItem(), row);
		}
		expandAll();
		if (reset) {
			save();
		}
	}

	void createFolder() {
		const auto folder = add(invisibleRootItem(), {
			{}, Tr(String::MainMenuFolder) });
		setCurrentItem(folder);
		save();
		editItem(folder);
	}

	void removeFolder() {
		const auto folder = currentItem();
		if (folder && Id(folder).isEmpty()) {
			const auto index = indexOfTopLevelItem(folder);
			const auto children = folder->takeChildren();
			delete takeTopLevelItem(index);
			insertTopLevelItems(index, children);
			save();
		}
	}

protected:
	void dropEvent(QDropEvent *event) override {
		const auto target = itemAt(event->position().toPoint());
		const auto source = currentItem();
		const auto parent = !target ? nullptr
			: (dropIndicatorPosition() == OnItem) ? target
			: target->parent();
		if (event->source() != this || !source || (parent
			&& (!Id(parent).isEmpty() || Id(source).isEmpty()
				|| Id(source) == kSettings))) {
			event->ignore();
			return;
		}
		QTreeWidget::dropEvent(event);
		if (event->isAccepted()) {
			if (parent) {
				parent->setExpanded(true);
			}
			save();
		}
	}

private:
	Item *add(Item *parent, const Row &row) {
		const auto blocker = QSignalBlocker(this);
		const auto item = new Item(parent);
		const auto folder = row.id.isEmpty();
		const auto label = folder ? Tr(String::MainMenuFolder) : _labels[row.id];
		item->setData(0, Qt::UserRole, row.id);
		item->setToolTip(0, label);
		item->setText(0, row.name.isEmpty() ? label : row.name);
		item->setFlags((item->flags() | Qt::ItemIsEditable)
			.setFlag(Qt::ItemIsDropEnabled, folder));
		if (folder) {
			auto font = item->font(0);
			font.setBold(true);
			item->setFont(0, font);
			item->setChildIndicatorPolicy(Item::ShowIndicator);
			for (const auto &child : row.children) {
				add(item, child);
			}
		} else if (row.id != kSettings) {
			item->setCheckState(0, row.visible ? Qt::Checked : Qt::Unchecked);
			item->setHidden(row.id == kCapture && !StreamerMode::Supported());
		}
		return item;
	}

	void save() {
		const auto json = QJsonDocument(Serialize(invisibleRootItem()));
		if (!Storage::ConfigSet(kLayout, QString::fromUtf8(
				json.toJson(QJsonDocument::Compact)))) {
			LOG(("Failed to save sidebar layout."));
			setHeaderLabel(Tr(String::MainMenuFailed));
			setHeaderHidden(false);
		} else {
			setHeaderHidden(true);
		}
	}

	QMap<QString, QString> _labels;
};

class Editor final : public Ui::RpWidget {
public:
	explicit Editor(QWidget *parent) : RpWidget(parent) {
		const auto tree = new Tree(this);
		const auto actions = new QWidget(this);
		const auto layout = new QHBoxLayout(actions);
		layout->setContentsMargins(0, 0, 0, 0);
		const auto button = [&](String label, auto method) {
			const auto result = new QPushButton(Tr(label), actions);
			layout->addWidget(result);
			connect(result, &QPushButton::clicked, tree, method);
			return result;
		};
		button(String::MainMenuFolder, &Tree::createFolder);
		const auto remove = button(String::MainMenuDelete, &Tree::removeFolder);
		button(String::MainMenuReset, [=] { tree->populate(true); });
		remove->setEnabled(false);
		connect(tree, &Tree::currentItemChanged, this, [=](Item *current) {
			remove->setEnabled(current && Id(current).isEmpty());
		});
		const auto colors = QStringLiteral(
			"QTreeWidget, QPushButton { background: %1; color: %2; border: 0; }"
			"QTreeWidget::item { padding: 6px; }"
			"QTreeWidget::item:selected, QPushButton:hover { background: %3; color: %2; }"
			"QPushButton { padding: 7px 2px; }"
			"QPushButton:disabled { color: %4; }");
		setStyleSheet(colors.arg(st::windowBg->c.name(), st::windowFg->c.name(),
			st::windowBgOver->c.name(), st::windowSubTextFg->c.name()));
		sizeValue() | rpl::on_next([=](QSize size) {
			const auto w = size.width();
			const auto h = actions->sizeHint().height();
			actions->setGeometry(0, 0, w, h);
			tree->setGeometry(0, h, w, height() - h);
		}, lifetime());
	}

private:
	int resizeGetHeight(int newWidth) override {
		return 23 * fontMetrics().height();
	}
};

auto Wrap(not_null<Ui::VerticalLayout*> parent) {
	return parent->add(object_ptr<Ui::SlideWrap<Ui::VerticalLayout>>(
		parent, object_ptr<Ui::VerticalLayout>(parent)));
}

} // namespace

Layout::Layout(not_null<Ui::VerticalLayout*> menu) : _menu(menu) {
	const auto add = [&](Ui::VerticalLayout *parent, const Row &row) {
		if (!row.name.isEmpty()) {
			_titles.insert(row.id, row.name);
		}
		if (!row.visible) {
			const auto hidden = Wrap(parent);
			hidden->toggle(false, anim::type::instant);
			parent = hidden->entity();
		}
		_containers.insert(row.id, parent->add(
			object_ptr<Ui::VerticalLayout>(parent)));
		if (row.id == kProfile) {
			_containers.insert(QString::fromUtf16(kBots), menu->add(
				object_ptr<Ui::VerticalLayout>(menu)));
		}
	};
	for (const auto &row : Load()) {
		if (!row.id.isEmpty()) {
			add(menu, row);
			continue;
		}
		const auto header = Wrap(menu);
		const auto body = Wrap(menu);
		body->toggle(false, anim::type::instant);
		const auto button = Settings::AddButtonWithIcon(
			header->entity(), rpl::single(row.name),
			st::mainMenuButton, { &st::menuIconExpand });
		button->setClickedCallback([=] {
			body->toggle(!body->toggled(), anim::type::normal);
		});
		for (const auto &child : row.children) {
			add(body->entity(), child);
		}
		header->toggleOn(body->entity()->heightValue() | rpl::map([](int h) {
			return h > 0;
		}), anim::type::instant);
	}
}

not_null<Ui::VerticalLayout*> Layout::container(const char16_t *item) const {
	return item ? _containers.value(QString::fromUtf16(item), _menu) : _menu.get();
}

rpl::producer<QString> Layout::title(
		const char16_t *item,
		rpl::producer<QString> fallback) const {
	const auto name = _titles.value(QString::fromUtf16(item));
	if (!name.isEmpty()) {
		return rpl::single(name);
	} else if (item == kCapture) {
		return rpl::single(Tr(String::MainMenuHideFromStreamTitle));
	}
	return std::move(fallback);
}

void AddSettings(Settings::Builder::SectionBuilder &builder) {
	builder.addSkip();
	builder.addSubsectionTitle(rpl::single(Tr(String::MainMenuVisible)));
	builder.addControl({
		.factory = [](not_null<Ui::VerticalLayout*> parent) {
			return object_ptr<Editor>(parent);
		},
		.id = u"vibegram/mainmenu/layout"_q,
		.title = rpl::single(Tr(String::CategoryMainMenu)),
	});
	builder.addDividerText(rpl::single(Tr(String::MainMenuHint)));
}

} // namespace Mod::MainMenu
