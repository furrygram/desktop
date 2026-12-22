#include "mod/mainmenu/mod_main_menu.h"

#include "mod/localization/mod_localization.h"
#include "mod/storage/mod_storage_qt.h"
#include "mod/streamermode/mod_streamermode.h"

#include "lang/lang_keys.h"
#include "settings/settings_builder.h"
#include "settings/settings_common.h"
#include "ui/widgets/buttons.h"
#include "ui/widgets/labels.h"
#include "ui/widgets/menu/menu_add_action_callback.h"
#include "ui/widgets/menu/menu_add_action_callback_factory.h"
#include "ui/vertical_list.h"
#include "ui/boxes/confirm_box.h"
#include "ui/wrap/slide_wrap.h"
#include "ui/wrap/vertical_layout.h"
#include "styles/style_menu_icons.h"
#include "styles/style_settings.h"
#include "styles/style_window.h"

#include <QtCore/QJsonArray>
#include <QtCore/QJsonDocument>
#include <QtCore/QJsonObject>
#include <QtCore/QSet>
#include <QtCore/QPointer>
#include <QtCore/QTimer>
#include <QtCore/QUuid>
#include <QtGui/QPainterPath>
#include <QtWidgets/QApplication>
#include <QtWidgets/QScrollArea>
#include "ui/controls/button_context_menu.h"
#include "ui/layers/generic_box.h"
#include "ui/widgets/fields/input_field.h"
#include "ui/widgets/popup_menu.h"
#include "window/window_session_controller.h"
#include "styles/style_boxes.h"
#include "styles/style_chat.h"

namespace Mod::MainMenu {
namespace {

using Localization::String;
using Localization::Tr;

const auto kLayout = u"mainmenu.layout.v1"_q;

struct MenuRow {
	QString id;
	QString name;
	bool visible = true;
	std::vector<MenuRow> children;
	QString folderId;
	bool expanded = false;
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

// Older layouts have no folder IDs. Keep their original array positions
// as stable IDs until the editor writes the layout with explicit IDs.
QString FolderId(const QJsonObject &obj, int index) {
	return obj.value(u"folderId"_q).toString(u"legacy-"_q + QString::number(index));
}

bool WriteLayout(const QJsonArray &layout) {
	return Storage::ConfigSet(kLayout, QString::fromUtf8(
		QJsonDocument(layout).toJson(QJsonDocument::Compact)));
}

bool SetExpanded(const QString &id, bool expanded) {
	auto layout = QJsonDocument::fromJson(
		Storage::ConfigString(kLayout).toUtf8()).array();
	for (auto i = 0; i < layout.size(); ++i) {
		auto obj = layout.at(i).toObject();
		if (obj.value(u"items"_q).isArray() && FolderId(obj, i) == id) {
			obj.insert(u"expanded"_q, expanded);
			layout.replace(i, obj);
			return WriteLayout(layout);
		}
	}
	return false;
}

std::vector<MenuRow> Load(bool reset = false) {
	const auto data = reset ? QString() : Storage::ConfigString(kLayout);
	const auto defaults = Defaults();
	auto remaining = QSet<QString>();
	for (const auto &[id, title] : defaults) {
		remaining.insert(id);
	}
	auto rows = std::vector<MenuRow>();
	const auto button = [&](QJsonObject obj, std::vector<MenuRow> &to) {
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
	const auto layout = QJsonDocument::fromJson(data.toUtf8()).array();
	for (auto i = 0; i < layout.size(); ++i) {
		const auto obj = layout.at(i).toObject();
		const auto items = obj.value(u"items"_q);
		if (!items.isArray()) {
			button(obj, rows);
			continue;
		}
		auto folder = MenuRow{ {}, Clean(obj.value(u"name"_q).toString()) };
		folder.folderId = FolderId(obj, i);
		folder.expanded = obj.value(u"expanded"_q).toBool();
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

QJsonArray Serialize(const std::vector<MenuRow> &rows) {
	auto result = QJsonArray();
	for (const auto &row : rows) {
		auto obj = QJsonObject();
		if (row.id.isEmpty()) {
			obj.insert(u"items"_q, Serialize(row.children));
			obj.insert(u"folderId"_q, row.folderId);
			obj.insert(u"expanded"_q, row.expanded);
		} else {
			obj.insert(u"id"_q, row.id);
			obj.insert(u"visible"_q, row.visible);
		}
		if (!row.name.isEmpty()) {
			obj.insert(u"name"_q, row.name);
		}
		result.append(obj);
	}
	return result;
}

struct Position {
	int parent = -1;
	int index = 0;
};

auto &List(std::vector<MenuRow> &rows, int parent) {
	return (parent < 0) ? rows : rows[parent].children;
}

// The destination is an insertion point before removing the source.
void Move(std::vector<MenuRow> &rows, Position from, Position to) {
	auto &source = List(rows, from.parent);
	auto &row = source[from.index];
	if (to.parent >= 0 && (row.id.isEmpty() || row.id == kSettings)) {
		return;
	}
	if (from.parent == to.parent && from.index < to.index) {
		--to.index;
	}
	if (from.parent < 0 && from.index < to.parent) {
		--to.parent;
	}
	auto moved = std::move(row);
	source.erase(source.begin() + from.index);
	auto &dest = List(rows, to.parent);
	dest.insert(dest.begin() + to.index, std::move(moved));
}

class Handle final : public Ui::RpWidget {
public:
	Handle(QWidget *parent, Fn<void(QPoint, bool)> drag)
	: RpWidget(parent)
	, _drag(std::move(drag)) {
		setCursor(Qt::OpenHandCursor);
	}

private:
	void paintEvent(QPaintEvent *) override {
		auto p = QPainter(this);
		const auto step = std::max(3, height() / 9);
		const auto half = 2 * step;
		const auto center = rect().center();
		p.setRenderHint(QPainter::Antialiasing);
		p.setPen(QPen(st::windowSubTextFg->c, step * 0.45,
			Qt::SolidLine, Qt::RoundCap));
		for (const auto offset : { -step, 0, step }) {
			const auto y = center.y() + offset;
			p.drawLine(center.x() - half, y, center.x() + half, y);
		}
	}

	void mousePressEvent(QMouseEvent *e) override {
		if (e->button() == Qt::LeftButton) {
			_start = e->globalPosition().toPoint();
			setCursor(Qt::ClosedHandCursor);
		}
	}

	void mouseMoveEvent(QMouseEvent *e) override {
		const auto point = e->globalPosition().toPoint();
		if (_start && (_active || (point - *_start).manhattanLength()
				>= QApplication::startDragDistance())) {
			_active = true;
			_drag(point, false);
		}
	}

	void mouseReleaseEvent(QMouseEvent *e) override {
		if (e->button() == Qt::LeftButton) {
			_start.reset();
			setCursor(Qt::OpenHandCursor);
			if (std::exchange(_active, false)) {
				_drag(e->globalPosition().toPoint(), true);
			}
		}
	}

	Fn<void(QPoint, bool)> _drag;
	std::optional<QPoint> _start;
	bool _active = false;
};

class Editor final : public Ui::VerticalLayout {
public:
	Editor(QWidget *parent, not_null<Window::SessionController*> controller)
	: VerticalLayout(parent)
	, _controller(controller) {
		for (const auto &[id, title] : Defaults()) {
			_labels.insert(id, title);
		}
		_marker = Ui::CreateChild<Ui::RpWidget>(this);
		_marker->setAttribute(Qt::WA_TransparentForMouseEvents);
		_marker->paintRequest() | rpl::on_next([=] {
			auto p = QPainter(_marker);
			p.setOpacity(_marker->height() > 2 ? 0.18 : 1.);
			p.fillRect(_marker->rect(), st::windowActiveTextFg->c);
		}, _marker->lifetime());
		_marker->hide();
		rebuild();
	}

private:
	struct Entry {
		Position position;
		Ui::SettingsButton *button;
	};

	MenuRow &at(Position pos) {
		return List(_rows, pos.parent)[pos.index];
	}

	QString label(const MenuRow &row) const {
		return row.name.isEmpty() ? _labels.value(row.id) : row.name;
	}

	void save(bool refresh = true) {
		// Another window may have toggled a folder while settings were open.
		auto expanded = QSet<QString>();
		for (const auto &row : Load()) {
			if (row.expanded) {
				expanded.insert(row.folderId);
			}
		}
		for (auto &row : _rows) {
			if (row.id.isEmpty()) {
				row.expanded = expanded.contains(row.folderId);
			}
		}
		if (!WriteLayout(Serialize(_rows))) {
			_controller->showToast(Tr(String::MainMenuFailed));
			_rows = Load();
			refresh = true;
		}
		if (refresh) {
			QTimer::singleShot(0, this, [=] { rebuild(); });
		}
	}

	void edit(std::optional<Position> pos) {
		const auto initial = pos ? label(at(*pos)) : QString();
		const auto title = pos
			? tr::lng_settings_rename_device(tr::now)
			: Tr(String::MainMenuFolder);
		const auto folder = pos && at(*pos).id.isEmpty();
		const auto weak = QPointer<Editor>(this);
		_controller->show(Box([=](not_null<Ui::GenericBox*> box) {
			box->setTitle(title);
			const auto name = Localization::Russian() ? u"Название"_q : u"Name"_q;
			box->addRow(object_ptr<Ui::FlatLabel>(
				box, rpl::single(name), st::defaultSubsectionTitle),
				st::boxRowPadding + style::margins(
					0, st::defaultSubsectionTitlePadding.top(), 0, 0));
			const auto field = box->addRow(object_ptr<Ui::InputField>(
				box, st::settingsDeviceName, rpl::single(name), initial),
				st::boxRowPadding - style::margins(
					st::settingsDeviceName.textMargins.left(), 0,
					st::settingsDeviceName.textMargins.right(), 0));
			field->setMaxLength(40);
			box->addSkip(st::boxRowPadding.bottom());
			const auto submit = [=] {
				if (!weak) {
					return;
				}
				const auto name = Clean(field->getLastText());
				if ((!pos || folder) && name.isEmpty()) {
					field->showError();
					return;
				}
				if (pos) {
					auto &row = at(*pos);
					row.name = (name == _labels.value(row.id)) ? QString() : name;
				} else {
					auto created = MenuRow{ {}, name };
					created.folderId = QUuid::createUuid().toString(QUuid::WithoutBraces);
					_rows.insert(_rows.begin(), std::move(created));
				}
				save();
				box->closeBox();
			};
			box->addButton(tr::lng_settings_save(), submit);
			field->submits() | rpl::on_next([=] { submit(); }, box->lifetime());
			box->addButton(tr::lng_cancel(), [=] { box->closeBox(); });
			box->setFocusCallback([=] {
				field->setFocus();
				field->selectAll();
			});
		}));
	}

	void deleteFolder(const QString &folderId) {
		const auto weak = QPointer<Editor>(this);
		const auto text = Localization::Russian()
			? u"Удалить папку? Все её пункты останутся в боковом меню."_q
			: u"Delete this folder? All of its items will remain in the side menu."_q;
		_controller->show(Ui::MakeConfirmBox({
			.text = text,
			.confirmed = [=] {
				if (!weak) return;
				const auto it = std::find_if(
					_rows.begin(), _rows.end(), [&](const MenuRow &row) {
						return row.id.isEmpty() && row.folderId == folderId;
					});
				if (it == _rows.end()) return;
				auto children = std::move(it->children);
				const auto position = _rows.erase(it);
				_rows.insert(position, children.begin(), children.end());
				save();
			},
			.confirmText = rpl::single(Tr(String::MainMenuDelete)),
			.confirmStyle = &st::attentionBoxButton,
		}));
	}

	void drag(Position from, QPoint global, bool finish) {
		const auto point = mapFromGlobal(global);
		const auto canNest = !at(from).id.isEmpty() && at(from).id != kSettings;
		auto to = Position{ -1, int(_rows.size()) };
		auto y = _entries.back().button->geometry().bottom();
		auto h = 2;
		for (const auto &entry : _entries) {
			const auto rect = entry.button->geometry();
			const auto pos = entry.position;
			if (point.y() > rect.bottom()) {
				continue;
			}
			const auto &row = at(pos);
			const auto dy = point.y() - rect.top();
			if (canNest && row.id.isEmpty() && dy >= rect.height() / 4
				&& dy < rect.height() * 3 / 4) {
				to = { pos.index, int(row.children.size()) };
				y = rect.top();
				h = rect.height();
			} else if (pos.parent >= 0 && (!canNest
					|| point.x() < st::settingsButton.iconLeft)) {
				to = { -1, pos.parent + 1 };
				y = rect.bottom();
				for (const auto &other : _entries) {
					if (other.position.parent == pos.parent) {
						y = other.button->geometry().bottom();
					}
				}
			} else {
				const auto after = dy >= rect.height() / 2;
				to = { pos.parent, pos.index + int(after) };
				y = after ? rect.bottom() : rect.top();
				if (after && row.id.isEmpty() && !row.children.empty()) {
					if (canNest) {
						to = { pos.index, 0 };
					} else {
						for (const auto &other : _entries) {
							if (other.position.parent == pos.index) {
								y = other.button->geometry().bottom();
							}
						}
					}
				}
			}
			break;
		}
		if (finish) {
			_marker->hide();
			if (point.x() >= 0 && point.x() < width()) {
				Move(_rows, from, to);
				save();
			}
		} else {
			const auto left = (to.parent < 0) ? 0 : st::settingsButton.iconLeft;
			_marker->setGeometry(left, y, width() - left, h);
			_marker->raise();
			_marker->show();
			for (auto p = parentWidget(); p; p = p->parentWidget()) {
				if (const auto scroll = qobject_cast<QScrollArea*>(p)) {
					scroll->ensureWidgetVisible(_marker, 0, 40);
					break;
				}
			}
		}
	}

	void append(Position pos) {
		const auto &row = at(pos);
		if (row.id == kCapture && !StreamerMode::Supported()) {
			return;
		}
		const auto folder = row.id.isEmpty();
		const auto indent = (pos.parent < 0) ? 0 : st::settingsButton.iconLeft;
		const auto button = add(object_ptr<Ui::SettingsButton>(
			this, rpl::single(label(row)), st::settingsButton));
		_entries.push_back({ pos, button });
		auto padding = st::settingsButton.padding;
		padding.setLeft(padding.left() + indent);
		button->setPaddingOverride(padding);
		const auto handle = Ui::CreateChild<Handle>(button, [=](QPoint p, bool done) {
			drag(pos, p, done);
		});
		handle->show();
		button->heightValue() | rpl::on_next([=](int h) {
			handle->setGeometry(indent, 0, st::settingsButton.padding.left(), h);
		}, handle->lifetime());
		if (folder || row.id == kSettings) {
			button->setClickedCallback([=] { edit(pos); });
		} else {
			// SetupButtonContextMenu accepts both mouse buttons. The default
			// toggle handler reacts to both, so drive the switch only from
			// AbstractButton's left-click (and keyboard activation) callback.
			const auto visible = button->lifetime().make_state<rpl::variable<bool>>(
				row.visible);
			button->toggleOn(visible->value(), true);
			button->setClickedCallback([=] {
				const auto enabled = !at(pos).visible;
				at(pos).visible = enabled;
				*visible = enabled;
				save(false);
			});
		}
		if (folder) {
			button->setColorOverride(st::windowActiveTextFg->c);
		}
		const auto folderId = row.folderId;
		Ui::SetupButtonContextMenu(button, &st::popupMenuWithIcons, [=](
				not_null<Ui::PopupMenu*> menu) {
			menu->addAction(tr::lng_settings_rename_device(tr::now),
				[=] { edit(pos); }, &st::menuIconEdit);
			if (folder) {
				Ui::Menu::CreateAddActionCallback(menu)({
					.text = Tr(String::MainMenuDelete),
					.handler = [=] { deleteFolder(folderId); },
					.icon = &st::menuIconDeleteAttention,
					.isAttention = true,
				});
			}
		});
	}

	void rebuild() {
		_entries.clear();
		clear();
		Settings::AddButtonWithIcon(this, rpl::single(Tr(String::MainMenuFolder)),
			st::settingsButton, { &st::menuIconAddToFolder }
		)->setClickedCallback([=] { edit(std::nullopt); });
		for (auto i = 0; i < int(_rows.size()); ++i) {
			append({ -1, i });
			for (auto j = 0; j < int(_rows[i].children.size()); ++j) {
				append({ i, j });
			}
		}
		Settings::AddButtonWithIcon(this, rpl::single(Tr(String::MainMenuReset)),
			st::settingsButton, { &st::menuIconRestore }
		)->setClickedCallback([=] {
			_rows = Load(true);
			save();
		});
		// Native footer: a top divider only, not a second shadow at the
		// bottom edge of the settings panel.
		Ui::AddDividerText(this, rpl::single(Tr(String::MainMenuHint)),
			st::defaultBoxDividerLabelPadding, st::defaultDividerLabel,
			RectPart::Top);
	}

	not_null<Window::SessionController*> _controller;
	std::vector<MenuRow> _rows = Load();
	QMap<QString, QString> _labels;
	std::vector<Entry> _entries;
	Ui::RpWidget *_marker = nullptr;
};

class FolderButton final : public Ui::SettingsButton {
public:
	FolderButton(QWidget *parent, const QString &name)
	: SettingsButton(parent, rpl::single(name), st::mainMenuButton) {
		auto padding = st::mainMenuButton.padding;
		padding.setRight(padding.right() + st::menuIconExpand.width());
		setPaddingOverride(padding);
	}

	void setExpanded(bool expanded) {
		_expanded = expanded;
		update();
	}

private:
	void paintEvent(QPaintEvent *e) override {
		SettingsButton::paintEvent(e);
		auto p = QPainter(this);
		p.setRenderHint(QPainter::Antialiasing);
		const auto color = _expanded
			? st::windowActiveTextFg->c
			: st::windowSubTextFg->c;
		const auto side = st::menuIconExpand.width();
		const auto left = st::mainMenuButton.iconLeft;
		const auto top = (height() - side) / 2;
		p.translate(rtl() ? width() - left - side : left, top);
		p.scale(side / 24., side / 24.);
		p.setPen(QPen(color, 1.65, Qt::SolidLine, Qt::RoundCap, Qt::RoundJoin));
		auto outline = QPainterPath();
		outline.moveTo(2, 18);
		outline.lineTo(2, 6);
		outline.quadTo(2, 4, 4, 4);
		outline.lineTo(9, 4);
		outline.lineTo(11.5, 6.5);
		outline.lineTo(19, 6.5);
		outline.quadTo(21, 6.5, 21, 8.5);
		outline.lineTo(21, _expanded ? 11 : 18);
		if (_expanded) {
			outline.lineTo(5, 11);
			outline.lineTo(2, 19);
		} else {
			outline.quadTo(21, 20, 19, 20);
			outline.lineTo(4, 20);
			outline.quadTo(2, 20, 2, 18);
		}
		p.drawPath(outline);
		if (_expanded) {
			p.setBrush(color);
			p.drawPolygon(QPolygonF{
				{ 2, 19.5 }, { 5, 11 }, { 23, 11 }, { 20, 19.5 } });
		}
		p.resetTransform();
		const auto center = left + side / 2.;
		p.translate(rtl() ? center : width() - center, height() / 2.);
		p.scale(side / 24., side / 24.);
		p.rotate(_expanded ? 90 : rtl() ? 180 : 0);
		p.setBrush(Qt::NoBrush);
		p.drawPolyline(QPolygonF{ { -2, -4 }, { 2, 0 }, { -2, 4 } });
	}

	bool _expanded = false;
};

auto Wrap(not_null<Ui::VerticalLayout*> parent, int indent = 0) {
	return parent->add(object_ptr<Ui::SlideWrap<Ui::VerticalLayout>>(
		parent, object_ptr<Ui::VerticalLayout>(parent)),
		{ indent, 0, 0, 0 });
}

} // namespace

Layout::Layout(not_null<Ui::VerticalLayout*> menu) : _menu(menu) {
	const auto add = [&](Ui::VerticalLayout *parent, const MenuRow &row) {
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
		const auto body = Wrap(menu, st::mainMenuButton.iconLeft);
		body->toggle(row.expanded, anim::type::instant);
		const auto button = header->entity()->add(
			object_ptr<FolderButton>(header->entity(), row.name));
		body->toggledValue() | rpl::on_next([=](bool expanded) {
			button->setExpanded(expanded);
		}, button->lifetime());
		button->setClickedCallback([body, id = row.folderId] {
			const auto expanded = !body->toggled();
			body->toggle(expanded, anim::type::normal);
			if (!SetExpanded(id, expanded)) {
				LOG(("Failed to save sidebar folder state."));
			}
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
	if (!item) {
		return std::move(fallback);
	}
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
		.factory = [controller = builder.controller()](not_null<Ui::VerticalLayout*> parent) {
			return object_ptr<Editor>(parent, controller);
		},
		.id = u"vibegram/mainmenu/layout"_q,
		.title = rpl::single(Tr(String::CategoryMainMenu)),
	});
}

} // namespace Mod::MainMenu
