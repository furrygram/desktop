#include "mod/mainmenu/mod_main_menu_drag.h"

#include <cstdlib>
#include <iostream>

using namespace Mod::MainMenu::DragLogic;

int main() {
	const auto check = [](bool ok, const char *description) {
		if (!ok) {
			std::cerr << "Menu drag: " << description << '\n';
			std::exit(1);
		}
	};
	const auto rows = std::vector<Row>{
		{ {-1, 0}, 0, 40 },
		{ {-1, 1}, 40, 40, true, 2 },
		{ {1, 0}, 80, 40 },
		{ {1, 1}, 120, 40 },
		{ {-1, 2}, 160, 40 },
		{ {-1, 3}, 200, 40, true, 0 },
	};
	const auto item = FindBlock(rows, {-1, 0});
	const auto folder = FindBlock(rows, {-1, 1});
	check(item.first == 0 && item.end == 1, "single item");
	check(folder.first == 1 && folder.end == 4, "folder contains both children");
	check(BlockHeight(rows, folder) == 120, "group height");
	auto into = ChooseTarget(rows, {-1, 0}, true, 4, 20, 60, 16);
	check(into.to == Position{1, 2} && into.boundary == 4
		&& into.folderHighlight == 1, "drop into folder center");
	auto child = ChooseTarget(rows, {-1, 0}, true, 4, 20, 87, 16);
	check(child.to == Position{1, 0} && child.boundary == 2, "insert before first child");
	auto empty = ChooseTarget(rows, {-1, 0}, true, 4, 20, 220, 16);
	check(empty.to == Position{3, 0} && empty.boundary == 6, "empty folder accepts item");
	auto unnest = ChooseTarget(rows, {1, 0}, true, 4, 0, 145, 16);
	check(unnest.to == Position{-1, 2}, "outdent item after folder");
	auto sideways = ChooseTarget(rows, {1, 0}, true, 4, 0, 100, 16);
	check(sideways.to.parent == -1, "horizontal drag out of source row");
	auto moveFolder = ChooseTarget(rows, {-1, 1}, false, 4, 20, 220, 16);
	check(moveFolder.to == Position{-1, 4}, "folder cannot nest");
	auto end = ChooseTarget(rows, {-1, 0}, true, 4, 20, 300, 16);
	check(end.to == Position{-1, 4} && end.boundary == 6, "drop below last row");
	check(NeighborShift(4, folder, 6, 120) == -120, "subsequent row moves up");
	check(NeighborShift(0, folder, 0, 120) == 120, "preceding row moves down");
	check(NeighborShift(2, folder, 6, 120) == 0, "source block not shifted as neighbor");
	check(GapTop(rows, folder, 6) == 120, "folder settles at bottom");
	check(GapTop(rows, folder, 0) == 0, "folder settles at top");
	check(!Changes({-1, 1}, {-1, 2}), "adjacent insertion is unchanged");
	check(Changes({-1, 1}, {0, 0}), "nesting changes position");
}
