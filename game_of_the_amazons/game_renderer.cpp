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

// Menu button calculation based on the actual array size (3 buttons)
static constexpr int kMenuButtonCount = 3;
static constexpr int kTotalMenuHeight = kMenuButtonCount * kButtonHeight + (kMenuButtonCount - 1) * kButtonSpacing;
static constexpr int kStartY = kCenterY - kTotalMenuHeight / 2;

/**
 * @brief Array defining the layout and text for all menu buttons.
 */
static const Button kMenuButtons[kMenuButtonCount] = {
	// 0: New Game
	{kCenterX - kButtonWidth / 2, kStartY + 0 * (kButtonHeight + kButtonSpacing),
	 kCenterX + kButtonWidth / 2, kStartY + 0 * (kButtonHeight + kButtonSpacing) + kButtonHeight,
	 _T("开始游戏")},

	// 1: Load Game
	{kCenterX - kButtonWidth / 2, kStartY + 1 * (kButtonHeight + kButtonSpacing),
	 kCenterX + kButtonWidth / 2, kStartY + 1 * (kButtonHeight + kButtonSpacing) + kButtonHeight,
	 _T("读取存档")},
	
	// 2: Exit Game
	{kCenterX - kButtonWidth / 2, kStartY + 2 * (kButtonHeight + kButtonSpacing),
	 kCenterX + kButtonWidth / 2, kStartY + 2 * (kButtonHeight + kButtonSpacing) + kButtonHeight,
	 _T("退出游戏")},
};

// Playing state button constants
static constexpr int kPlayingButtonCount = 1;
static constexpr int kSideButtonXStart = GameRenderer::kBoardXStart;

// Save button position: 50px below the board bottom line.
static constexpr int kSaveButtonY = GameRenderer::kBoardYStart + GameModel::kBoardSize * GameRenderer::kCellSizePx + 20;

/**
 * @brief Array defining the layout and text for all playing state buttons (e.g., Save).
 */
static const Button kPlayingButtons[kPlayingButtonCount] = {
	// 0: Save Game
	{kSideButtonXStart, kSaveButtonY,
	 kSideButtonXStart + kButtonWidth, kSaveButtonY + kButtonHeight,
	_T("存档")}
};

// ----------------------------------------------------
// Static Helper Functions (Internal Linkage)
// ----------------------------------------------------

/**
 * @brief Converts logical board coordinates (row, col) to pixel coordinate of the cell center.
 * * @param row The row index (0-9).
 * @param col The column index (0-9).
 * @param out_x Pointer to store the center X pixel coordinate.
 * @param out_y Pointer to store the center Y pixel coordinate.
 */
static void LogicalToPixelCenter(int row, int col, int* out_x, int* out_y) {
	*out_x = GameRenderer::kBoardXStart + col * GameRenderer::kCellSizePx + GameRenderer::kCellSizePx / 2;
	*out_y = GameRenderer::kBoardYStart + row * GameRenderer::kCellSizePx + GameRenderer::kCellSizePx / 2;
}


// ----------------------------------------------------
// Initialization and Lifecycle
// ----------------------------------------------------

/**
 * @brief Constructor for the renderer.
 */
GameRenderer::GameRenderer() {}

/**
 * @brief Destructor cleans up graphics resources by closing the EasyX window.
 */
GameRenderer::~GameRenderer() {
	closegraph();
}

/**
 * @brief Initializes the graphics window and sets the window title.
 */
void GameRenderer::Initialize() {
	initgraph(kWindowWidth, kWindowHeight, EW_SHOWCONSOLE);
	SetWindowText(::GetHWnd(), _T("亚马逊战棋 - The Game of the Amazons"));
}


// ----------------------------------------------------
// Rendering Control
// ----------------------------------------------------

/**
 * @brief Starts batch drawing (prevents screen flicker) and clears background.
 */
void GameRenderer::BeginRender() {
	BeginBatchDraw();
	setbkcolor(RGB(240, 240, 240)); // Light grey background
	cleardevice();
}

/**
 * @brief Ends batch drawing and presents the frame on screen.
 */
void GameRenderer::EndRender() {
	EndBatchDraw();
}


// ----------------------------------------------------
// Auxiliary Drawing Functions (Private)
// ----------------------------------------------------

/**
 * @brief Draws the background highlight for a single board cell.
 * * @param coord The logical coordinate (row, col) of the cell.
 * @param color The color to use for the highlight.
 */
void GameRenderer::DrawHighLight(const Coordinate& coord, COLORREF color) const {
	int x1 = kBoardXStart + coord.col * kCellSizePx;
	int y1 = kBoardYStart + coord.row * kCellSizePx;
	int x2 = kBoardXStart + (coord.col + 1) * kCellSizePx;
	int y2 = kBoardYStart + (coord.row + 1) * kCellSizePx;

	setfillcolor(color);

	solidrectangle(x1, y1, x2, y2);
}

/**
 * @brief Draws the checkerboard-style game board background.
 */
void GameRenderer::DrawBoard() {
	for (int i = 0; i < GameModel::kBoardSize; ++i) {
		for (int j = 0; j < GameModel::kBoardSize; ++j) {
			// Alternate cell colors for a board-like appearance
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

/**
 * @brief Draw a single cell content (amazon, arrow or empty) at the given logical coordinates.
 * * @param row The row index.
 * @param col The column index.
 * @param state The cell state (kWhiteAmazon, kBlackAmazon, kArrow, kEmpty).
 */
void GameRenderer::DrawCell(int row, int col, CellState state) const {
	int x_center, y_center;
	LogicalToPixelCenter(row, col, &x_center, &y_center);

	switch (state) {
		case kWhiteAmazon:
			// White amazon: draw white filled circle with black outline
			setfillcolor(WHITE);
			setlinecolor(BLACK);
			fillcircle(x_center, y_center, kCellSizePx / 3);
			break;

		case kBlackAmazon:
			// Black amazon: draw black filled circle
			setfillcolor(BLACK);
			setlinecolor(BLACK);
			fillcircle(x_center, y_center, kCellSizePx / 3);
			break;

		case kArrow:
			// Arrow: draw a small red square
			setfillcolor(BLUE);
			fillcircle(x_center, y_center, kCellSizePx / 3);
			break;

		default:
			// Empty cell: nothing to draw here
			break;
	}
}


// ----------------------------------------------------
// Core Drawing Functions (Public)
// ----------------------------------------------------

/**
 * @brief Draws the main menu screen with the defined buttons.
 */
void GameRenderer::DrawMenu() {
	cleardevice();
	
	// Draw Title
	settextstyle(30, 0, _T("楷体"));
	settextcolor(BLACK);
	// Center the title horizontally and place it above the buttons
	outtextxy(kCenterX - textwidth(_T("亚马逊战棋")) / 2, kStartY - 50, _T("亚马逊战棋"));

	// Draw Buttons
	setlinecolor(BLACK);
	for (int i = 0; i < kMenuButtonCount; ++i) {
		const Button & btn = kMenuButtons[i];

		rectangle(btn.x1, btn.y1, btn.x2, btn.y2);

		// Center text within the button
		int text_x = btn.x1 + (btn.x2 - btn.x1) / 2 - textwidth(btn.text) / 2;
		int text_y = btn.y1 + (btn.y2 - btn.y1) / 2 - textheight(btn.text) / 2;
		outtextxy(text_x, text_y, btn.text);
	}
}

/**
 * @brief Draws the entire game scene including board, highlights, pieces and UI text.
 * * @param model The current state of the GameModel.
 * @param selected_amazon Pointer to the coordinate of the currently selected Amazon.
 * @param highlighted_move_targets Coordinates of legal move targets.
 * @param highlighted_arrow_targets Coordinates of legal arrow targets.
 */
void GameRenderer::DrawGame(const GameModel& model,
							const Coordinate* selected_amazon,
							const std::vector<Coordinate>& highlighted_move_targets,
							const std::vector<Coordinate>& highlighted_arrow_targets) {
	// 1. Draw the base checkerboard
	DrawBoard();

	// 2. Draw move targets highlight (Green)
	for (const Coordinate& coord : highlighted_move_targets) {
		COLORREF kColorHighlight = ((coord.row + coord.col) % 2 == 0) ? kColorLightGreen : kColorDarkGreen;
		DrawHighLight(coord, kColorHighlight);
	}

	// 3. Draw arrow targets highlight (Green)
	for (const Coordinate& coord : highlighted_arrow_targets) {
		COLORREF kColorHighlight = ((coord.row + coord.col) % 2 == 0) ? kColorLightGreen : kColorDarkGreen;
		DrawHighLight(coord, kColorHighlight);
	}

	// 4. Draw selection overlay for the chosen amazon (Orange)
	if (selected_amazon) {
		DrawHighLight(*selected_amazon, kColorSelection);

		setfillcolor(kColorSelection);
		int x, y;
		LogicalToPixelCenter(selected_amazon->row, selected_amazon->col, &x, &y);

		// Use ROP mode to overlay a circular mask effect on the piece itself
		setrop2(R2_MASKPEN);
		solidcircle(x, y, kCellSizePx / 3);
		setrop2(R2_COPYPEN); // Reset ROP mode
	}

	// 5. Draw all pieces (amazons and arrows) on top of the board and highlights
	// Assuming GameModel::GetBoard() returns the board array
	const int (&board)[GameModel::kBoardSize][GameModel::kBoardSize] = model.GetBoard();
	for (int i = 0; i < GameModel::kBoardSize; ++i) {
		for (int j = 0; j < GameModel::kBoardSize; ++j) {
			DrawCell(i, j, static_cast<CellState>(board[i][j]));
		}
	}

	// 6. Draw side/save buttons
	settextstyle(20, 0, _T("楷体"));
	settextcolor(BLACK);
	for (int i = 0; i < kPlayingButtonCount; ++i) {
		const Button& btn = kPlayingButtons[i];
		rectangle(btn.x1, btn.y1, btn.x2, btn.y2);
		int text_x = btn.x1 + (btn.x2 - btn.x1) / 2 - textwidth(btn.text) / 2;
		int text_y = btn.y1 + (btn.y2 - btn.y1) / 2 - textheight(btn.text) / 2;
		outtextxy(text_x, text_y, btn.text);
	}

	// 7. Draw current player status text
	// Assuming GameModel::GetCurrentPlayer() returns the current player's CellState
	const TCHAR* player_name = (model.GetCurrentPlayer() == kWhiteAmazon) ? _T("白方") : _T("黑方");
	TCHAR text_buffer[100];
	_stprintf_s(text_buffer, 100, _T("轮到%s行棋"), player_name);
	
	// Place text in the extra space below the board
	outtextxy(
		kSideButtonXStart,
		kBoardYStart + GameModel::kBoardSize * kCellSizePx + 50 + kButtonHeight + 10, // Below the save button
		text_buffer
	);
}


// ----------------------------------------------------
// Input and Coordinate Handling
// ----------------------------------------------------

/**
 * @brief Checks if a pixel coordinate corresponds to a menu button.
 * * @param x X-coordinate of the click.
 * @param y Y-coordinate of the click.
 * @return The index of the clicked button (0, 1, 2, ...) or -1 if none.
 */
int GameRenderer::GetMenuButtonIndex(int x, int y) const {
	for (int i = 0; i < kMenuButtonCount; ++i) {
		const Button & btn = kMenuButtons[i];
		if (x >= btn.x1 && x <= btn.x2 && y >= btn.y1 && y <= btn.y2) {
			return i;
		}
	}
	return -1;
}

/**
 * @brief Checks if a pixel coordinate corresponds to a playing state button (e.g., Save).
 * * @param x X-coordinate of the click.
 * @param y Y-coordinate of the click.
 * @return The index of the clicked button (0, 1, 2, ...) or -1 if none.
 */
int GameRenderer::GetPlayingButtonIndex(int x, int y) const {
	for (int i = 0; i < kPlayingButtonCount; ++i) {
		const Button& btn = kPlayingButtons[i];
		if (x >= btn.x1 && x <= btn.x2 && y >= btn.y1 && y <= btn.y2) {
			return i;
		}
	}
	return -1;
}

/**
 * @brief Convert a pixel coordinate into logical board coordinates. Returns false if outside board area.
 * * @param x_pixel X-coordinate in pixels.
 * @param y_pixel Y-coordinate in pixels.
 * @param out_coord Pointer to store the resulting board coordinate.
 * @return true if the pixel is within the board boundaries, false otherwise.
 */
bool GameRenderer::PixelToLogical(int x_pixel, int y_pixel, Coordinate* out_coord) const {
	// Validate that the pixel is inside the board rectangle
	if (x_pixel < kBoardXStart || x_pixel >= kBoardXStart + GameModel::kBoardSize * kCellSizePx ||
		y_pixel < kBoardYStart || y_pixel >= kBoardYStart + GameModel::kBoardSize * kCellSizePx) {
		return false;
	}

	// Map pixels to 0-based column and row indices
	out_coord->col = (x_pixel - kBoardXStart) / kCellSizePx;
	out_coord->row = (y_pixel - kBoardYStart) / kCellSizePx;

	return true;
}