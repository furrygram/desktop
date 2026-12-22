#pragma once

#include <optional>
#include <vector>

namespace Mod::MainMenu::DragLogic {

struct Position {
	int parent = -1;
	int index = 0;
	friend bool operator==(const Position &, const Position &) = default;
};

struct Row {
	Position position;
	int top = 0;
	int height = 0;
	bool folder = false;
	int children = 0;
};

struct Block {
	int first = -1;
	int end = -1; // exclusive
	[[nodiscard]] bool contains(int index) const {
		return index >= first && index < end;
	}
};

struct Target {
	Position to;
	int boundary = 0; // original visible row boundary
	int folderHighlight = -1;
};

[[nodiscard]] Block FindBlock(const std::vector<Row> &rows, Position source);
[[nodiscard]] Target ChooseTarget(
	const std::vector<Row> &rows,
	Position source,
	bool canNest,
	int rootCount,
	int y,
	bool outdent,
	Target previous,
	std::optional<Position> resume = std::nullopt);
[[nodiscard]] bool Outdent(bool previous, int startX, int x, int indent);
[[nodiscard]] int BlockHeight(const std::vector<Row> &rows, Block block);
[[nodiscard]] int NeighborShift(int index, Block block, int boundary, int height);
[[nodiscard]] int GapTop(const std::vector<Row> &rows, Block block, int boundary);
[[nodiscard]] bool Changes(Position source, Position destination);

} // namespace Mod::MainMenu::DragLogic
