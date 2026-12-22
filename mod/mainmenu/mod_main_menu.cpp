#include "mod/mainmenu/mod_main_menu.h"
#include "mod/mainmenu/mod_main_menu_drag.h"
#include "ui/effects/animations.h"
#include "ui/style/style_core_scale.h"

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
#include <QtWidgets/QScrollBar>
#include <QtGui/QCursor>
#include <cmath>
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

using DragLogic::Position;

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
	enum class Phase { Move, Drop, Cancel };
	using Callback = Fn<void(QPoint, QPoint, Phase)>;

	Handle(QWidget *parent, Callback drag)
	: RpWidget(parent)
	, _drag(std::move(drag)) {
		setCursor(Qt::OpenHandCursor);
		events() | rpl::on_next([=](not_null<QEvent*> e) {
			if (e->type() == QEvent::UngrabMouse && _start) {
				finish(QCursor::pos(), Phase::Cancel);
			}
		}, lifetime());
	}

	void reset() {
		_start.reset();
		_active = false;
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
			e->accept();
		} else {
			e->ignore();
		}
	}

	void mouseMoveEvent(QMouseEvent *e) override {
		const auto point = e->globalPosition().toPoint();
		if (!_start) return;
		if (!(e->buttons() & Qt::LeftButton)) {
			finish(point, Phase::Cancel);
			return;
		}
		if (_active || (point - *_start).manhattanLength()
				>= QApplication::startDragDistance()) {
			_active = true;
			_drag(*_start, point, Phase::Move);
			e->accept();
		}
	}

	void mouseReleaseEvent(QMouseEvent *e) override {
		if (e->button() == Qt::LeftButton) {
			finish(e->globalPosition().toPoint(), Phase::Drop);
			e->accept();
		}
	}


	void finish(QPoint global, Phase phase) {
		const auto start = _start;
		const auto active = _active;
		reset();
		if (start && active) _drag(*start, global, phase);
	}

	Callback _drag;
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
			const auto color = st::windowActiveTextFg->c;
			p.setRenderHint(QPainter::Antialiasing);
			auto fill = color;
			fill.setAlphaF(0.13);
			p.setBrush(fill);
			p.setPen(QPen(color, style::ConvertScale(1)));
			p.drawRoundedRect(_marker->rect().adjusted(1, 1, -1, -1),
				style::ConvertScale(5), style::ConvertScale(5));
		}, _marker->lifetime());
		_marker->hide();
		_gapMarker = Ui::CreateChild<Ui::RpWidget>(this);
		_gapMarker->setAttribute(Qt::WA_TransparentForMouseEvents);
		_gapMarker->paintRequest() | rpl::on_next([=] {
			auto p = QPainter(_gapMarker);
			p.setRenderHint(QPainter::Antialiasing);
			auto color = st::windowSubTextFg->c;
			color.setAlphaF(0.10);
			p.setBrush(color);
			p.setPen(Qt::NoPen);
			p.drawRoundedRect(_gapMarker->rect().adjusted(2, 2, -2, -2),
				style::ConvertScale(5), style::ConvertScale(5));
		}, _gapMarker->lifetime());
		_gapMarker->hide();
		_scrollTimer.setInterval(16);
		QObject::connect(&_scrollTimer, &QTimer::timeout, this, [=] { autoScroll(); });
		rebuild();
	}

	~Editor() override {
		resetDrag();
	}

protected:
	void hideEvent(QHideEvent *e) override {
		resetDrag();
		Ui::VerticalLayout::hideEvent(e);
	}

private:
	struct Entry {
		Position position;
		Ui::SettingsButton *button = nullptr;
		Handle *handle = nullptr;
		int layoutIndex = 0;
		int shift = 0;
		int fromShift = 0;
		int targetShift = 0;
	};
	struct DragState {
		Position source;
		DragLogic::Block block;
		int grab = 0;
		int startX = 0;
		DragLogic::Target target;
		QPoint global;
		bool outdent = false;
		std::optional<Position> resume;
		int previewIndent = 0;
		int targetIndent = 0;
		bool settling = false;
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

	std::vector<DragLogic::Row> visualRows() {
		auto result = std::vector<DragLogic::Row>();
		result.reserve(_entries.size());
		for (const auto &entry : _entries) {
			const auto &row = at(entry.position);
			result.push_back({
				entry.position,
				entry.button->y() - entry.shift,
				entry.button->height(),
				row.id.isEmpty(),
				int(row.children.size()),
			});
		}
		return result;
	}

	void setShift(int index, int shift) {
		auto &entry = _entries[index];
		entry.shift = shift;
		setVerticalShift(entry.layoutIndex, shift);
	}

	void raiseDraggedRows() {
		if (!_dragState) return;
		for (auto i = _dragState->block.first; i < _dragState->block.end; ++i) {
			_entries[i].button->raise();
		}
	}

	void setPreviewIndent(int indent) {
		if (!_dragState) return;
		auto &state = *_dragState;
		auto &entry = _entries[state.block.first];
		state.previewIndent = indent;
		auto padding = st::settingsButton.padding;
		padding.setLeft(padding.left() + indent);
		entry.button->setPaddingOverride(padding);
		entry.handle->move(indent, 0);
		entry.button->update();
	}

	void animateIndent(bool nested) {
		if (!_dragState) return;
		auto &state = *_dragState;
		const auto indent = nested ? st::settingsButton.iconLeft : 0;
		if (state.targetIndent == indent) return;
		state.targetIndent = indent;
		_indentAnimation.stop();
		_indentAnimation.start([=] {
			if (!_dragState) return;
			setPreviewIndent(int(std::lround(_indentAnimation.value(indent))));
		}, state.previewIndent, indent, crl::time(120), anim::easeOutCubic);
	}

	void updateFolderHighlight() {
		if (!_dragState || _dragState->settling) return;
		const auto &state = *_dragState;
		const auto &target = state.target;
		if (!insideDropArea(state.global)) {
			_marker->hide();
			_gapMarker->hide();
			return;
		}
		if (DragLogic::Changes(state.source, target.to)) {
			const auto rows = visualRows();
			const auto indent = target.to.parent < 0
				? 0 : st::settingsButton.iconLeft;
			_gapMarker->setGeometry(indent,
				DragLogic::GapTop(rows, state.block, target.boundary),
				width() - indent, DragLogic::BlockHeight(rows, state.block));
			_gapMarker->raise();
			_gapMarker->show();
		} else {
			_gapMarker->hide();
		}
		if (target.folderHighlight >= 0) {
			const auto rect = _entries[target.folderHighlight].button->geometry();
			_marker->setGeometry(rect.adjusted(2, 1, -2, -1));
			_marker->raise();
			_marker->show();
		} else {
			_marker->hide();
		}
		raiseDraggedRows();
	}

	void animateRows(const std::vector<int> &targets) {
		auto changed = false;
		for (auto i = 0, count = int(_entries.size()); i != count; ++i) {
			changed |= (_entries[i].targetShift != targets[i]);
		}
		if (!changed) return;
		_shiftAnimation.stop();
		for (auto i = 0, count = int(_entries.size()); i != count; ++i) {
			auto &entry = _entries[i];
			entry.fromShift = entry.shift;
			entry.targetShift = targets[i];
		}
		_shiftAnimation.start([=] {
			if (!_dragState) return;
			const auto progress = _shiftAnimation.value(1.);
			for (auto i = 0, count = int(_entries.size()); i != count; ++i) {
				if (!_dragState->settling && _dragState->block.contains(i)) continue;
				const auto &entry = _entries[i];
				setShift(i, int(std::lround(entry.fromShift
					+ (entry.targetShift - entry.fromShift) * progress)));
			}
			updateFolderHighlight();
		}, 0., 1., crl::time(160), anim::easeOutCubic);
	}

	bool insideDropArea(QPoint global) const {
		if (!rect().contains(mapFromGlobal(global))) return false;
		if (!_dragScroll) return true;
		const auto viewport = _dragScroll->viewport();
		return viewport->rect().contains(viewport->mapFromGlobal(global));
	}

	void beginDrag(Position from, QPoint start) {
		const auto rows = visualRows();
		const auto block = DragLogic::FindBlock(rows, from);
		if (block.first < 0) return;
		++_dragSerial;
		_dragState = DragState{
			.source = from,
			.block = block,
			.grab = std::clamp(mapFromGlobal(start).y() - rows[block.first].top,
				0, DragLogic::BlockHeight(rows, block) - 1),
			.startX = mapFromGlobal(start).x(),
			.target = { from, block.first },
			.previewIndent = from.parent < 0 ? 0 : st::settingsButton.iconLeft,
			.targetIndent = from.parent < 0 ? 0 : st::settingsButton.iconLeft,
		};
		for (auto parent = parentWidget(); parent; parent = parent->parentWidget()) {
			if (const auto scroll = qobject_cast<QScrollArea*>(parent)) {
				_dragScroll = scroll;
				break;
			}
		}
		for (auto i = block.first; i < block.end; ++i) {
			_entries[i].button->setForceRippled(true);
		}
		raiseDraggedRows();
	}

	int scrollDelta(QPoint global) const {
		if (!_dragScroll) return 0;
		const auto view = _dragScroll->viewport();
		const auto point = view->mapFromGlobal(global);
		if (point.x() < 0 || point.x() >= view->width()) return 0;
		const auto edge = style::ConvertScale(38);
		const auto amount = [&](int distance) {
			return std::clamp(1 + distance / 4, 1, style::ConvertScale(14));
		};
		const auto bar = _dragScroll->verticalScrollBar();
		if (point.y() < edge && bar->value() > bar->minimum()) {
			return -amount(edge - point.y());
		}
		if (point.y() > view->height() - edge && bar->value() < bar->maximum()) {
			return amount(point.y() - (view->height() - edge));
		}
		return 0;
	}

	void autoScroll() {
		if (!_dragState || _dragState->settling || !_dragScroll) {
			_scrollTimer.stop();
			return;
		}
		const auto delta = scrollDelta(_dragState->global);
		if (!delta) {
			_scrollTimer.stop();
			return;
		}
		auto bar = _dragScroll->verticalScrollBar();
		const auto before = bar->value();
		bar->setValue(before + delta);
		if (bar->value() != before) updateDrag(_dragState->global);
	}

	void updateDrag(QPoint global) {
		if (!_dragState || _dragState->settling) return;
		auto &state = *_dragState;
		state.global = global;
		const auto rows = visualRows();
		const auto point = mapFromGlobal(global);
		const auto block = state.block;
		const auto height = DragLogic::BlockHeight(rows, block);
		const auto canNest = !at(state.source).id.isEmpty()
			&& at(state.source).id != kSettings;
		const auto wasOutdent = state.outdent;
		state.outdent = canNest && DragLogic::Outdent(state.outdent,
			state.startX, point.x(), st::settingsButton.iconLeft);
		if (state.outdent && !wasOutdent) {
			state.resume = state.target.to.parent >= 0
				? std::optional<Position>(state.target.to) : std::nullopt;
		}
		state.target = DragLogic::ChooseTarget(rows, state.source, canNest,
			int(_rows.size()), point.y(), state.outdent, state.target,
			(wasOutdent && !state.outdent) ? state.resume : std::nullopt);
		if (!state.outdent) state.resume.reset();
		animateIndent(state.target.to.parent >= 0);
		const auto top = std::clamp(point.y() - state.grab,
			rows.front().top, rows.back().top + rows.back().height - height);
		const auto draggedShift = top - rows[block.first].top;
		auto targets = std::vector<int>(_entries.size());
		for (auto i = 0, count = int(_entries.size()); i != count; ++i) {
			if (block.contains(i)) {
				setShift(i, draggedShift);
				_entries[i].targetShift = draggedShift;
				targets[i] = draggedShift;
			} else {
				targets[i] = DragLogic::NeighborShift(i, block,
					state.target.boundary, height);
			}
		}
		animateRows(targets);
		updateFolderHighlight();
		raiseDraggedRows();
		if (scrollDelta(global)) {
			if (!_scrollTimer.isActive()) _scrollTimer.start();
		} else {
			_scrollTimer.stop();
		}
	}

	void resetDrag() {
		++_dragSerial;
		_scrollTimer.stop();
		_shiftAnimation.stop();
		_indentAnimation.stop();
		_marker->hide();
		_gapMarker->hide();
		if (_dragState) {
			setPreviewIndent(_dragState->source.parent < 0
				? 0 : st::settingsButton.iconLeft);
			for (auto i = 0, count = int(_entries.size()); i != count; ++i) {
				auto &entry = _entries[i];
				setShift(i, 0);
				entry.fromShift = entry.targetShift = 0;
				if (_dragState->block.contains(i)) {
					entry.button->setForceRippled(false);
					entry.handle->reset();
				}
			}
		}
		_dragState.reset();
		_dragScroll = nullptr;
	}

	void finishDrag(QPoint global, bool apply) {
		if (!_dragState || _dragState->settling) return;
		updateDrag(global);
		auto &state = *_dragState;
		const auto rows = visualRows();
		const auto block = state.block;
		apply &= insideDropArea(global) && DragLogic::Changes(state.source, state.target.to);
		const auto destination = state.target.to;
		const auto source = state.source;
		const auto height = DragLogic::BlockHeight(rows, block);
		const auto finalTop = apply
			? DragLogic::GapTop(rows, block, state.target.boundary)
			: rows[block.first].top;
		const auto finalShift = finalTop - rows[block.first].top;
		animateIndent(apply ? destination.parent >= 0 : source.parent >= 0);
		state.settling = true;
		_scrollTimer.stop();
		_marker->hide();
		_gapMarker->hide();
		auto targets = std::vector<int>(_entries.size());
		for (auto i = 0, count = int(_entries.size()); i != count; ++i) {
			targets[i] = block.contains(i) ? finalShift : apply
				? DragLogic::NeighborShift(i, block, state.target.boundary, height)
				: 0;
		}
		animateRows(targets);
		const auto serial = _dragSerial;
		QTimer::singleShot(180, this, [=] {
			if (!_dragState || serial != _dragSerial) return;
			resetDrag();
			if (apply) {
				Move(_rows, source, destination);
				save();
			}
		});
	}

	void drag(Position from, QPoint start, QPoint global, Handle::Phase phase) {
		if (phase == Handle::Phase::Move) {
			if (!_dragState) beginDrag(from, start);
			updateDrag(global);
		} else {
			finishDrag(global, phase == Handle::Phase::Drop);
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
		const auto layoutIndex = count() - 1;
		auto padding = st::settingsButton.padding;
		padding.setLeft(padding.left() + indent);
		button->setPaddingOverride(padding);
		const auto handle = Ui::CreateChild<Handle>(button, [=](
				QPoint start, QPoint point, Handle::Phase phase) {
			drag(pos, start, point, phase);
		});
		_entries.push_back({ pos, button, handle, layoutIndex });
		handle->setGeometry(indent, 0, st::settingsButton.padding.left(),
			button->height());
		handle->show();
		button->heightValue() | rpl::on_next([=](int h) {
			handle->setGeometry(handle->x(), 0, st::settingsButton.padding.left(), h);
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
		resetDrag();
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
	Ui::RpWidget *_gapMarker = nullptr;
	std::optional<DragState> _dragState;
	QPointer<QScrollArea> _dragScroll;
	QTimer _scrollTimer;
	Ui::Animations::Simple _shiftAnimation;
	Ui::Animations::Simple _indentAnimation;
	int _dragSerial = 0;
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
