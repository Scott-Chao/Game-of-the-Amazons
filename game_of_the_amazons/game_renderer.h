#ifndef GAME_RENDERER_H_
#define GAME_RENDERER_H_

#include <graphics.h>
#include <tchar.h>
#include <vector>
#include "game_model.h" // Requires Coordinate, CellState, and GameModel definition

/**
 * @brief Structure to define button coordinates and text for UI elements.
 */
struct Button {
	int x1, y1, x2, y2;
	const TCHAR* text;
};

/**
 * @brief Manages all graphics and visual output for the game using the EasyX library.
 * All rendering constants are defined within this class.
 */
class GameRenderer {
public:
	// --- Rendering Constants (Dimensions & Colors) ---
	// Using static constexpr allows these definitions to live in the header without
	// causing LNK2005 errors in multiple compilation units.

	/** Cell size in pixels */
	static constexpr int kCellSizePx = 75;

	/** Board starting X coordinate relative to the window */
	static constexpr int kBoardXStart = 40;
	/** Board starting Y coordinate relative to the window */
	static constexpr int kBoardYStart = 40;

	/** Extra space reserved below the board for UI elements (150px) */
	static constexpr int kExtraHeight = 150; 

	/** Calculated total window width */
	static constexpr int kWindowWidth = kBoardXStart * 2 + GameModel::kBoardSize * kCellSizePx;
	/** Calculated total window height */
	static constexpr int kWindowHeight = kBoardYStart * 2 + GameModel::kBoardSize * kCellSizePx + kExtraHeight;

	// Colors
	static constexpr COLORREF kColorLightBrown = RGB(210, 180, 140);
	static constexpr COLORREF kColorDarkBrown = RGB(160, 82, 45);
	static constexpr COLORREF kColorLightGreen = RGB(173, 255, 47); // Green for valid targets
	static constexpr COLORREF kColorDarkGreen = RGB(107, 142, 35); // Green for valid targets
	static constexpr COLORREF kColorSelection = RGB(255, 165, 0);   // Orange for selected piece

	// --- Lifecycle ---
	GameRenderer();
	~GameRenderer();

	/**
	 * @brief Initializes the graphics window with defined dimensions.
	 */
	void Initialize();

	// --- Rendering Control ---
	/**
	 * @brief Starts batch drawing (prevents screen flicker).
	 */
	void BeginRender();
	
	/**
	 * @brief Ends batch drawing and presents the frame.
	 */
	void EndRender();

	// --- Core Drawing ---
	/**
	 * @brief Draws the main menu screen with all buttons.
	 */
	void DrawMenu();

	/**
	 * @brief Draws the game board, pieces, highlights, and status text.
	 * * @param model The current state of the GameModel.
	 * @param selected_amazon Pointer to the coordinate of the currently selected Amazon (S or D).
	 * @param highlighted_move_targets Coordinates of legal move targets (D positions).
	 * @param highlighted_arrow_targets Coordinates of legal arrow targets (R positions).
	 */
	void DrawGame(const GameModel& model,
						const Coordinate* selected_amazon = nullptr,
						const std::vector<Coordinate>& highlighted_move_targets = {},
						const std::vector<Coordinate>& highlighted_arrow_targets = {});

	// --- Input Handling ---
	/**
	 * @brief Converts pixel coordinates (from mouse input) to logical board coordinates (row, col).
	 * * @param x_pixel X-coordinate in pixels.
	 * @param y_pixel Y-coordinate in pixels.
	 * @param out_coord Pointer to store the resulting board coordinate.
	 * @return true if the pixel is within the board boundaries, false otherwise.
	 */
	bool PixelToLogical(int x_pixel, int y_pixel, Coordinate* out_coord) const;

	/**
	 * @brief Checks if a pixel coordinate corresponds to a menu button.
	 * * @param x X-coordinate of the click.
	 * @param y Y-coordinate of the click.
	 * @return The index of the clicked button (0, 1, 2, ...) or -1 if none.
	 */
	int GetMenuButtonIndex(int x, int y) const;

	/**
	 * @brief Checks if a pixel coordinate corresponds to a playing state button (e.g., Save).
	 * * @param x X-coordinate of the click.
	 * @param y Y-coordinate of the click.
	 * @return The index of the clicked button (0, 1, 2, ...) or -1 if none.
	 */
	int GetPlayingButtonIndex(int x, int y) const;

private:
	/**
	 * @brief Draws the content (Amazon or Arrow) inside a single board cell.
	 * * @param row The row index.
	 * @param col The column index.
	 * @param state The cell state (kWhiteAmazon, kBlackAmazon, kArrow, kEmpty).
	 */
	void DrawCell(int row, int col, CellState state) const;

	/**
	 * @brief Draws the checkerboard pattern (light and dark squares).
	 */
	void DrawBoard();

	/**
	 * @brief Draws the background highlight for a single board cell.
	 * * @param coord The logical coordinate (row, col) of the cell.
	 * @param color The color to use for the highlight.
	 */
	void DrawHighLight(const Coordinate& coord, COLORREF color) const;
};

#endif