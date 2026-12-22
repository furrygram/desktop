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
	const auto rootStart = Target{ {-1, 0}, 0 };
	const auto childStart = Target{ {1, 0}, 2, 1 };
	auto into = ChooseTarget(rows, {-1, 0}, true, 4, 60, false, rootStart);
	check(into.to == Position{1, 0} && into.boundary == 2
		&& into.folderHighlight == 1, "folder center opens gap below header");
	auto hold = ChooseTarget(rows, {-1, 0}, true, 4, 60, false, into);
	check(hold.to == into.to && hold.boundary == into.boundary,
		"opened gap keeps destination despite moving rows");
	auto child = ChooseTarget(rows, {-1, 0}, true, 4, 112, false, into);
	check(child.to == Position{1, 1} && child.boundary == 3
		&& child.folderHighlight == 1, "child insertion highlights parent");
	auto visualHeader = ChooseTarget(rows, {-1, 0}, true, 4, 20, false, into);
	check(visualHeader.to == Position{1, 0}, "hit shifted folder header");
	auto before = ChooseTarget(rows, {-1, 0}, true, 4, 43, false, rootStart);
	check(before.to == Position{-1, 1} && before.folderHighlight == -1,
		"header top edge inserts outside folder");
	auto after = ChooseTarget(rows, {-1, 0}, true, 4, 76, false, rootStart);
	check(after.to == Position{-1, 2} && after.boundary == 4,
		"header bottom edge inserts after whole folder");
	auto empty = ChooseTarget(rows, {-1, 0}, true, 4, 220, false, rootStart);
	check(empty.to == Position{3, 0} && empty.boundary == 6
		&& empty.folderHighlight == 5, "empty folder accepts item");
	auto unnest = ChooseTarget(rows, {1, 0}, true, 4, 145, true, childStart);
	check(unnest.to == Position{-1, 2}, "outdent item after folder");
	auto sideways = ChooseTarget(rows, {1, 0}, true, 4, 100, true, childStart);
	check(sideways.to.parent == -1 && sideways.folderHighlight == -1,
		"horizontal drag out of source gap");
	auto resume = ChooseTarget(rows, {1, 0}, true, 4, 145, false,
		unnest, childStart.to);
	check(resume.to == childStart.to && resume.folderHighlight == 1,
		"move right to restore nesting without vertical movement");
	check(!Outdent(false, 20, 15, 16), "small lateral movement is not outdent");
	check(Outdent(false, 20, 12, 16), "left gesture outdents");
	check(Outdent(true, 20, 15, 16), "hysteresis prevents flicker");
	check(!Outdent(true, 20, 17, 16), "right movement clears outdent");
	auto moveFolder = ChooseTarget(rows, {-1, 1}, false, 4, 220, false, {{-1, 1}, 1});
	check(moveFolder.to == Position{-1, 4}, "folder cannot nest");
	auto end = ChooseTarget(rows, {-1, 0}, true, 4, 300, false, rootStart);
	check(end.to == Position{-1, 4} && end.boundary == 6, "drop below last row");
	check(NeighborShift(4, folder, 6, 120) == -120, "subsequent row moves up");
	check(NeighborShift(0, folder, 0, 120) == 120, "preceding row moves down");
	check(NeighborShift(2, folder, 6, 120) == 0, "source block not shifted as neighbor");
	check(GapTop(rows, folder, 6) == 120, "folder settles at bottom");
	check(GapTop(rows, folder, 0) == 0, "folder settles at top");
	check(!Changes({-1, 1}, {-1, 2}), "adjacent insertion is unchanged");
	check(Changes({-1, 1}, {0, 0}), "nesting changes position");
}
