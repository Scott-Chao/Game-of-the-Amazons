#include "game_renderer.h"
#include "game_model.h" // For kBoardSize constant usage
#include <cmath>
#include <tchar.h>
#include <windows.h>

// ----------------------------------------------------
// UI Constants and Data (Internal Linkage)
// ----------------------------------------------------

// Button geometry constants
static constexpr int kButtonWidth = 200;
static constexpr int kButtonHeight = 50;
static constexpr int kButtonSpacing = 20;

// Center coordinates of the window
static constexpr int kCenterY = GameRenderer::kWindowHeight / 2;
static constexpr int kCenterX = GameRenderer::kWindowWidth / 2;

// Menu button calculation based on the actual array size
static constexpr int kMenuButtonCount = 4;
static constexpr int kTotalMenuHeight = kMenuButtonCount * kButtonHeight + (kMenuButtonCount - 1) * kButtonSpacing;
static constexpr int kStartY = kCenterY - kTotalMenuHeight / 2;

// Menu buttons layout and labels
static const Button kMenuButtons[kMenuButtonCount] = {
	// 0: New Game
	{kCenterX - kButtonWidth / 2, kStartY + 0 * (kButtonHeight + kButtonSpacing),
	 kCenterX + kButtonWidth / 2, kStartY + 0 * (kButtonHeight + kButtonSpacing) + kButtonHeight,
	 _T("开始游戏")},

	// 1: Load Game
	{kCenterX - kButtonWidth / 2, kStartY + 1 * (kButtonHeight + kButtonSpacing),
	 kCenterX + kButtonWidth / 2, kStartY + 1 * (kButtonHeight + kButtonSpacing) + kButtonHeight,
	 _T("读取存档")},
	
	// 2: Mode Select
	{kCenterX - kButtonWidth / 2, kStartY + 2 * (kButtonHeight + kButtonSpacing),
	 kCenterX + kButtonWidth / 2, kStartY + 2 * (kButtonHeight + kButtonSpacing) + kButtonHeight,
	 _T("选择模式")},

	// 3: Exit Game
	{kCenterX - kButtonWidth / 2, kStartY + 3 * (kButtonHeight + kButtonSpacing),
	 kCenterX + kButtonWidth / 2, kStartY + 3 * (kButtonHeight + kButtonSpacing) + kButtonHeight,
	 _T("退出游戏")}
};

// Playing state button constants
static constexpr int kPlayingButtonCount = 1;
static constexpr int kSideButtonXStart = GameRenderer::kBoardXStart;
// Save button Y position below the board
static constexpr int kSaveButtonY = GameRenderer::kBoardYStart + GameModel::kBoardSize * GameRenderer::kCellSizePx + 20;

static const Button kPlayingButtons[kPlayingButtonCount] = {
	// 0: Save Game
	{kSideButtonXStart, kSaveButtonY,
	 kSideButtonXStart + kButtonWidth, kSaveButtonY + kButtonHeight,
	_T("暂停游戏")}
};

// Paused state button constants;
static constexpr int kPausedButtonCount = 3;
static const Button kPausedButtons[kPausedButtonCount] = {
    {kCenterX - kButtonWidth / 2, kStartY + 0 * (kButtonHeight + kButtonSpacing),
     kCenterX + kButtonWidth / 2, kStartY + 0 * (kButtonHeight + kButtonSpacing) + kButtonHeight,
     _T("继续游戏")},

    {kCenterX - kButtonWidth / 2, kStartY + 1 * (kButtonHeight + kButtonSpacing),
     kCenterX + kButtonWidth / 2, kStartY + 1 * (kButtonHeight + kButtonSpacing) + kButtonHeight,
     _T("保存游戏")},

    {kCenterX - kButtonWidth / 2, kStartY + 2 * (kButtonHeight + kButtonSpacing),
     kCenterX + kButtonWidth / 2, kStartY + 2 * (kButtonHeight + kButtonSpacing) + kButtonHeight,
     _T("返回主菜单")}
};

// Mode selection buttons
static constexpr int kModeSelectButtonCount = 4;
static constexpr int kTotalModeSelectHeight = kModeSelectButtonCount * kButtonHeight + (kModeSelectButtonCount - 1) * kButtonSpacing;
static constexpr int kModeSelectStartY = kCenterY - kTotalModeSelectHeight / 2;

static const Button kModeSelectButtons[kModeSelectButtonCount] = {
	{kCenterX - kButtonWidth / 2, kModeSelectStartY + 0 * (kButtonHeight + kButtonSpacing),
	 kCenterX + kButtonWidth / 2, kModeSelectStartY + 0 * (kButtonHeight + kButtonSpacing) + kButtonHeight,
	 _T("双人模式")},

	{kCenterX - kButtonWidth / 2, kModeSelectStartY + 1 * (kButtonHeight + kButtonSpacing),
	 kCenterX + kButtonWidth / 2, kModeSelectStartY + 1 * (kButtonHeight + kButtonSpacing) + kButtonHeight,
	 _T("AI 黑棋")},
	
	{kCenterX - kButtonWidth / 2, kModeSelectStartY + 2 * (kButtonHeight + kButtonSpacing),
	 kCenterX + kButtonWidth / 2, kModeSelectStartY + 2 * (kButtonHeight + kButtonSpacing) + kButtonHeight,
	 _T("AI 白棋")},

	{kCenterX - kButtonWidth / 2, kModeSelectStartY + 3 * (kButtonHeight + kButtonSpacing),
	 kCenterX + kButtonWidth / 2, kModeSelectStartY + 3 * (kButtonHeight + kButtonSpacing) + kButtonHeight,
	 _T("返回主菜单")}
};

// Game over button constants
static constexpr int kGameOverButtonCount = 1;
static const Button kGameOverButton = {
    kCenterX - kButtonWidth / 2, kCenterY + 100,
    kCenterX + kButtonWidth / 2, kCenterY + 100 + kButtonHeight,
    _T("返回主菜单")
};

// ----------------------------------------------------
// Static Helper Functions (Internal Linkage)
// ----------------------------------------------------

// Convert logical board coordinates to pixel center for drawing circles, etc.
static void LogicalToPixelCenter(int row, int col, int* out_x, int* out_y) {
	*out_x = GameRenderer::kBoardXStart + col * GameRenderer::kCellSizePx + GameRenderer::kCellSizePx / 2;
	*out_y = GameRenderer::kBoardYStart + row * GameRenderer::kCellSizePx + GameRenderer::kCellSizePx / 2;
}

// Convert pixel coordinates to logical board coordinates
bool GameRenderer::PixelToLogical(int x_pixel, int y_pixel, Coordinate* out_coord) const {
	if (x_pixel < kBoardXStart || x_pixel >= kBoardXStart + GameModel::kBoardSize * kCellSizePx ||
		y_pixel < kBoardYStart || y_pixel >= kBoardYStart + GameModel::kBoardSize * kCellSizePx) {
		return false;
	}

	out_coord->col = (x_pixel - kBoardXStart) / kCellSizePx;
	out_coord->row = (y_pixel - kBoardYStart) / kCellSizePx;

	return true;
}

// ----------------------------------------------------
// Initialization and Lifecycle
// ----------------------------------------------------

GameRenderer::GameRenderer() {}

GameRenderer::~GameRenderer() {
	closegraph();
}

void GameRenderer::Initialize() {
	initgraph(kWindowWidth, kWindowHeight, EW_SHOWCONSOLE);
	SetWindowText(::GetHWnd(), _T("亚马逊战棋 - The Game of the Amazons"));
}

// ----------------------------------------------------
// Rendering Control
// ----------------------------------------------------

void GameRenderer::BeginRender() {
	BeginBatchDraw();
	setbkcolor(RGB(240, 240, 240)); // Light grey background
	cleardevice();
}

void GameRenderer::EndRender() {
	EndBatchDraw();
}

// ----------------------------------------------------
// Auxiliary Drawing Functions (Private)
// ----------------------------------------------------

void GameRenderer::DrawHighLight(const Coordinate& coord, COLORREF color) const {
	int x1 = kBoardXStart + coord.col * kCellSizePx;
	int y1 = kBoardYStart + coord.row * kCellSizePx;
	int x2 = kBoardXStart + (coord.col + 1) * kCellSizePx;
	int y2 = kBoardYStart + (coord.row + 1) * kCellSizePx;

	setfillcolor(color);

	solidrectangle(x1, y1, x2, y2);
}

void GameRenderer::DrawBoard() {
	for (int i = 0; i < GameModel::kBoardSize; ++i) {
		for (int j = 0; j < GameModel::kBoardSize; ++j) {
			COLORREF color = ((i + j) % 2 == 0) ? kColorLightBrown : kColorDarkBrown;
			setfillcolor(color);

			int x1 = kBoardXStart + j * kCellSizePx;
			int y1 = kBoardYStart + i * kCellSizePx;
			int x2 = kBoardXStart + (j + 1) * kCellSizePx;
			int y2 = kBoardYStart + (i + 1) * kCellSizePx;

			solidrectangle(x1, y1, x2, y2);
		}
	}
}

void GameRenderer::DrawCell(int row, int col, CellState state) const {
	int x_center, y_center;
	LogicalToPixelCenter(row, col, &x_center, &y_center);

	switch (state) {
		case kWhiteAmazon:
			setfillcolor(WHITE);
			setlinecolor(BLACK);
			fillcircle(x_center, y_center, kCellSizePx / 3);
			break;

		case kBlackAmazon:
			setfillcolor(BLACK);
			setlinecolor(BLACK);
			fillcircle(x_center, y_center, kCellSizePx / 3);
			break;

		case kArrow:
			// Represent arrows with a filled blue circle for visibility
			setfillcolor(BLUE);
			fillcircle(x_center, y_center, kCellSizePx / 3);
			break;

		default:
			break;
	}
}

// ----------------------------------------------------
// Core Drawing Functions (Public)
// ----------------------------------------------------

void GameRenderer::DrawMenu() {
	cleardevice();
	
	settextstyle(30, 0, _T("楷体"));
	settextcolor(BLACK);
	outtextxy(kCenterX - textwidth(_T("亚马逊战棋")) / 2, kStartY - 50, _T("亚马逊战棋"));

	setlinecolor(BLACK);
	for (int i = 0; i < kMenuButtonCount; ++i) {
		const Button & btn = kMenuButtons[i];

		rectangle(btn.x1, btn.y1, btn.x2, btn.y2);

		int text_x = btn.x1 + (btn.x2 - btn.x1) / 2 - textwidth(btn.text) / 2;
		int text_y = btn.y1 + (btn.y2 - btn.y1) / 2 - textheight(btn.text) / 2;
		outtextxy(text_x, text_y, btn.text);
	}
}

void GameRenderer::DrawModeSelectMenu() {
	cleardevice();
	
	settextstyle(30, 0, _T("楷体"));
	settextcolor(BLACK);
	outtextxy(kCenterX - textwidth(_T("选择对战模式")) / 2, kStartY - 50, _T("选择对战模式"));

	setlinecolor(BLACK);
	for (int i = 0; i < kModeSelectButtonCount; ++i) {
		const Button & btn = kModeSelectButtons[i];

		rectangle(btn.x1, btn.y1, btn.x2, btn.y2);

		int text_x = btn.x1 + (btn.x2 - btn.x1) / 2 - textwidth(btn.text) / 2;
		int text_y = btn.y1 + (btn.y2 - btn.y1) / 2 - textheight(btn.text) / 2;
		outtextxy(text_x, text_y, btn.text);
	}
}

void GameRenderer::DrawPaused() {
    cleardevice();
    
    settextstyle(40, 0, _T("楷体"));
    settextcolor(BLACK);
    setbkmode(TRANSPARENT);
    
    const TCHAR* title = _T("游戏已暂停");
    outtextxy(kCenterX - textwidth(title) / 2, kStartY - 80, title);

    setlinecolor(BLACK);
    settextstyle(30, 0, _T("楷体"));

    for (int i = 0; i < kPausedButtonCount; ++i) {
        const Button& btn = kPausedButtons[i];
        rectangle(btn.x1, btn.y1, btn.x2, btn.y2);

        int text_x = btn.x1 + (btn.x2 - btn.x1) / 2 - textwidth(btn.text) / 2;
        int text_y = btn.y1 + (btn.y2 - btn.y1) / 2 - textheight(btn.text) / 2;
        outtextxy(text_x, text_y, btn.text);
    }
}

void GameRenderer::DrawGame(const GameModel& model,
					 const Coordinate* selected_amazon,
					 const std::vector<Coordinate>& highlighted_move_targets,
					 const std::vector<Coordinate>& highlighted_arrow_targets) {
	// 1. Draw board background
	DrawBoard();

	// 2. Draw move targets highlights
	for (const Coordinate& coord : highlighted_move_targets) {
		COLORREF kColorHighlight = ((coord.row + coord.col) % 2 == 0) ? kColorLightGreen : kColorDarkGreen;
		DrawHighLight(coord, kColorHighlight);
	}

	// 3. Draw arrow targets highlights
	for (const Coordinate& coord : highlighted_arrow_targets) {
		COLORREF kColorHighlight = ((coord.row + coord.col) % 2 == 0) ? kColorLightGreen : kColorDarkGreen;
		DrawHighLight(coord, kColorHighlight);
	}

	// 4. Draw selection overlay for the chosen amazon
	if (selected_amazon) {
		DrawHighLight(*selected_amazon, kColorSelection);

		setfillcolor(kColorSelection);
		int x, y;
		LogicalToPixelCenter(selected_amazon->row, selected_amazon->col, &x, &y);

		setrop2(R2_MASKPEN);
		solidcircle(x, y, kCellSizePx / 3);
		setrop2(R2_COPYPEN);
	}

	// 5. Draw pieces on top
	for (int i = 0; i < GameModel::kBoardSize; ++i) {
		for (int j = 0; j < GameModel::kBoardSize; ++j) {
			CellState cell_state = model.GetCellState(i, j);
			DrawCell(i, j, cell_state);
		}
	}

	// 6. Draw playing buttons (save)
	settextstyle(25, 0, _T("楷体"));
	settextcolor(BLACK);
	for (int i = 0; i < kPlayingButtonCount; ++i) {
		const Button& btn = kPlayingButtons[i];
		rectangle(btn.x1, btn.y1, btn.x2, btn.y2);
		int text_x = btn.x1 + (btn.x2 - btn.x1) / 2 - textwidth(btn.text) / 2;
		int text_y = btn.y1 + (btn.y2 - btn.y1) / 2 - textheight(btn.text) / 2;
		outtextxy(text_x, text_y, btn.text);
	}

	// 7. Draw current player status text below the board
	const TCHAR* player_name = (model.GetCurrentPlayer() == kWhiteAmazon) ? _T("白方") : _T("黑方");
	TCHAR text_buffer[100];
	_stprintf_s(text_buffer, 100, _T("轮到%s行棋"), player_name);

	settextstyle(20, 0, _T("楷体"));
	outtextxy(
		kSideButtonXStart,
		kBoardYStart + GameModel::kBoardSize * kCellSizePx + 50 + kButtonHeight + 10,
		text_buffer
	);
}

void GameRenderer::DrawGameOver(const GameModel& model) {
    cleardevice();

    settextstyle(60, 0, _T("楷体"));
    settextcolor(BLACK);
    setbkmode(TRANSPARENT);

    const TCHAR* title = _T("游戏结束");
    outtextxy(kCenterX - textwidth(title) / 2, kCenterY - 100, title);

    int loser_id = model.GetCurrentPlayer();
    const TCHAR* winner_name = (loser_id == kWhiteAmazon) ? _T("黑方胜利！") : _T("白方胜利！");
    
    settextstyle(40, 0, _T("楷体"));
	if (loser_id == kWhiteAmazon) {
		settextcolor(BLACK);
	} else {
		settextcolor(RGB(200, 0, 0));
	}

    outtextxy(kCenterX - textwidth(winner_name) / 2, kCenterY, winner_name);

    setlinecolor(BLACK);
    settextcolor(BLACK);
    settextstyle(30, 0, _T("楷体"));
    
    rectangle(kGameOverButton.x1, kGameOverButton.y1, kGameOverButton.x2, kGameOverButton.y2);
    int tx = kGameOverButton.x1 + (kGameOverButton.x2 - kGameOverButton.x1) / 2 - textwidth(kGameOverButton.text) / 2;
    int ty = kGameOverButton.y1 + (kGameOverButton.y2 - kGameOverButton.y1) / 2 - textheight(kGameOverButton.text) / 2;
    outtextxy(tx, ty, kGameOverButton.text);
}

// ----------------------------------------------------
// Input and Coordinate Handling
// ----------------------------------------------------

int GameRenderer::GetMenuButtonIndex(int x, int y) const {
	for (int i = 0; i < kMenuButtonCount; ++i) {
		const Button & btn = kMenuButtons[i];
		if (x >= btn.x1 && x <= btn.x2 && y >= btn.y1 && y <= btn.y2) {
			return i;
		}
	}
	return -1;
}

int GameRenderer::GetPlayingButtonIndex(int x, int y) const {
	for (int i = 0; i < kPlayingButtonCount; ++i) {
		const Button& btn = kPlayingButtons[i];
		if (x >= btn.x1 && x <= btn.x2 && y >= btn.y1 && y <= btn.y2) {
			return i;
		}
	}
	return -1;
}

int GameRenderer::GetPausedButtonIndex(int x, int y) const {
    for (int i = 0; i < kPausedButtonCount; ++i) {
        const Button& btn = kPausedButtons[i];
        if (x >= btn.x1 && x <= btn.x2 && y >= btn.y1 && y <= btn.y2) {
            return i;
        }
    }
    return -1;
}

int GameRenderer::GetModeSelectButtonIndex(int x, int y) const {
	for (int i = 0; i < kModeSelectButtonCount; ++i) {
		const Button& btn = kModeSelectButtons[i];
		if (x >= btn.x1 && x <= btn.x2 && y >= btn.y1 && y <= btn.y2) {
			return i;
		}
	}
	return -1;
}

int GameRenderer::GetGameOverButtonIndex(int x, int y) const {
    if (x >= kGameOverButton.x1 && x <= kGameOverButton.x2 && 
        y >= kGameOverButton.y1 && y <= kGameOverButton.y2) {
        return 0;
    }
    return -1;
}
