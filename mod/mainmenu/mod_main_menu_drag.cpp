#include "mod/mainmenu/mod_main_menu_drag.h"

namespace Mod::MainMenu::DragLogic {
namespace {

int Boundary(const std::vector<Row> &rows, Position to) {
	const auto count = int(rows.size());
	for (auto i = 0; i != count; ++i) {
		const auto p = rows[i].position;
		if (to.parent < 0) {
			if (p.parent < 0 && p.index >= to.index) return i;
		} else if ((p.parent == to.parent && p.index >= to.index)
			|| (p.parent < 0 && p.index > to.parent)) {
			return i;
		}
	}
	return count;
}

} // namespace

Block FindBlock(const std::vector<Row> &rows, Position source) {
	const auto count = int(rows.size());
	for (auto i = 0; i != count; ++i) {
		if (rows[i].position != source) continue;
		auto end = i + 1;
		if (rows[i].folder) {
			while (end < count && rows[end].position.parent == source.index) {
				++end;
			}
		}
		return { i, end };
	}
	return {};
}

Target ChooseTarget(
		const std::vector<Row> &rows,
		Position source,
		bool canNest,
		int rootCount,
		int x,
		int y,
		int indent) {
	const auto target = [&](Position to, int highlight = -1) {
		return Target{ to, Boundary(rows, to), highlight };
	};
	const auto block = FindBlock(rows, source);
	if (block.first < 0) return target(source);
	for (auto i = 0, count = int(rows.size()); i != count; ++i) {
		const auto &row = rows[i];
		const auto p = row.position;
		if (y >= row.top + row.height) continue;
		if (block.contains(i) && !(source.parent >= 0 && x < indent)) {
			return target(source);
		}
		const auto dy = y - row.top;
		const auto after = dy >= row.height / 2;
		if (row.folder) {
			if (canNest && dy >= row.height / 4
				&& dy < row.height * 3 / 4) {
				return target({ p.index, row.children }, i);
			}
			if (canNest && dy >= row.height * 3 / 4 && row.children) {
				return target({ p.index, 0 });
			}
			return target({ -1, p.index + int(after) });
		}
		if (p.parent >= 0 && (!canNest || x < indent)) {
			const auto folder = FindBlock(rows, { -1, p.parent });
			const auto afterFolder = folder.first >= 0
				&& y >= (rows[folder.first].top
					+ BlockHeight(rows, folder) / 2);
			return target({ -1, p.parent + int(afterFolder) });
		}
		return target({ p.parent, p.index + int(after) });
	}
	return target({ -1, rootCount });
}

int BlockHeight(const std::vector<Row> &rows, Block block) {
	const auto &last = rows[block.end - 1];
	return last.top + last.height - rows[block.first].top;
}

int NeighborShift(int index, Block block, int boundary, int height) {
	if (boundary <= block.first && index >= boundary && index < block.first) {
		return height;
	}
	if (boundary >= block.end && index >= block.end && index < boundary) {
		return -height;
	}
	return 0;
}

int GapTop(const std::vector<Row> &rows, Block block, int boundary) {
	if (boundary <= block.first) return rows[boundary].top;
	if (boundary < block.end) return rows[block.first].top;
	const auto bottom = boundary == int(rows.size())
		? rows.back().top + rows.back().height
		: rows[boundary].top;
	return bottom - BlockHeight(rows, block);
}

bool Changes(Position source, Position destination) {
	return source.parent != destination.parent
		|| (destination.index != source.index && destination.index != source.index + 1);
}

} // namespace Mod::MainMenu::DragLogic
