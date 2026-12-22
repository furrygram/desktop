#include "mod/mainmenu/mod_main_menu_drag.h"

#include <algorithm>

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

bool Outdent(bool previous, int startX, int x, int indent) {
	// Lateral intent is relative to the actual grab point. Hysteresis keeps
	// a few pixels of hand jitter from alternating between root and child.
	const auto distance = std::max(1, std::min(startX, std::max(4, indent / 2)));
	return x <= startX - (previous ? std::max(1, distance / 2) : distance);
}

Target ChooseTarget(
		const std::vector<Row> &rows,
		Position source,
		bool canNest,
		int rootCount,
		int y,
		bool outdent,
		Target previous,
		std::optional<Position> resume) {
	const auto target = [&](Position to) {
		const auto folder = to.parent < 0
			? Block{}
			: FindBlock(rows, { -1, to.parent });
		return Target{ to, Boundary(rows, to), folder.first };
	};
	const auto block = FindBlock(rows, source);
	if (block.first < 0) return target(source);
	const auto height = BlockHeight(rows, block);
	const auto gap = GapTop(rows, block, previous.boundary);
	const auto top = [&](int i) {
		return rows[i].top
			+ NeighborShift(i, block, previous.boundary, height);
	};
	const auto outside = [&](int parent) {
		const auto folder = FindBlock(rows, { -1, parent });
		if (folder.first < 0) return target({ -1, parent });
		const auto first = top(folder.first);
		auto bottom = first + rows[folder.first].height;
		for (auto i = folder.first; i < folder.end; ++i) {
			if (!block.contains(i)) {
				bottom = std::max(bottom, top(i) + rows[i].height);
			}
		}
		if (previous.to.parent == parent) bottom = std::max(bottom, gap + height);
		return target({ -1, parent + int(y >= (first + bottom) / 2) });
	};

	// Hit-test the settled layout, not the original positions. Within the
	// opened gap retain the destination; animated rows cannot steal it.
	if (y >= gap && y < gap + height) {
		if (outdent && previous.to.parent >= 0) return outside(previous.to.parent);
		if (canNest && !outdent && resume && previous.to.parent < 0
			&& (previous.to.index == resume->parent
				|| previous.to.index == resume->parent + 1)) {
			return target(*resume);
		}
		return target(previous.to);
	}
	for (auto i = 0, count = int(rows.size()); i != count; ++i) {
		if (block.contains(i)) continue;
		const auto &row = rows[i];
		const auto p = row.position;
		const auto dy = y - top(i);
		if (dy >= row.height) continue;
		const auto after = dy >= row.height / 2;
		if (row.folder) {
			if (canNest && !outdent && dy >= row.height / 4
				&& dy < row.height * 3 / 4) {
				// The gap immediately below the highlighted header is
				// visible even when the folder has many children.
				return target({ p.index, 0 });
			}
			return target({ -1, p.index + int(after) });
		}
		if (p.parent >= 0 && (!canNest || outdent)) {
			return outside(p.parent);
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
