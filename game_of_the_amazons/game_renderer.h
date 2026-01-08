#ifndef GAME_RENDERER_H_
#define GAME_RENDERER_H_

#include <graphics.h>
#include <tchar.h>
#include <vector>
#include <string>

#include "game_model.h"

// Simple structure describing a rectangular UI button.
struct Button {
    int x1, y1, x2, y2;
    const TCHAR* text;
};

// Responsible for all visual output using EasyX.
// Manages drawing the board, pieces, UI buttons, and menus.
class GameRenderer {
 public:
    // -------------------------------------------------------------------------
    // Layout Constants (Exposed for Controller Logic)
    // -------------------------------------------------------------------------

    // Board & Window Dimensions
    static constexpr int kCellSizePx = 75;
    static constexpr int kBoardXStart = 40;
    static constexpr int kBoardYStart = 40;
    static constexpr int kExtraHeight = 200;

    static constexpr int kWindowWidth = kBoardXStart * 2 + GameModel::kBoardSize * kCellSizePx;
    static constexpr int kWindowHeight = kBoardYStart * 2 + GameModel::kBoardSize * kCellSizePx + kExtraHeight;

    static constexpr int kCenterX = kWindowWidth / 2;
    static constexpr int kCenterY = kWindowHeight / 2;

    // General Button Dimensions
    static constexpr int kButtonWidth = 200;
    static constexpr int kButtonHeight = 50;
    static constexpr int kButtonSpacing = 20;

    // Save/Load Menu Layout
    static constexpr int kListWidth = 400;
    static constexpr int kListHeight = 300;
    static constexpr int kListX = (kWindowWidth - kListWidth) / 2;
    static constexpr int kListY = 100;
    static constexpr int kItemHeight = 40;

    // Pagination Controls
    static constexpr int kItemsPerPage = kListHeight / kItemHeight;
    static constexpr int kPageCtrlY = kListY + kListHeight + 10;
    static constexpr int kPageBtnWidth = 80;
    static constexpr int kPageBtnHeight = 30;

    // Input Box (Save/Rename)
    static constexpr int kInputBoxY = kPageCtrlY + kPageBtnHeight + 20;
    static constexpr int kInputBoxH = 40;

    // Action Buttons (Save/Load/Rename)
    static constexpr int kActionBtnY = kInputBoxY + kInputBoxH + 20;
    static constexpr int kActionBtnWidth = 180;
    static constexpr int kActionBtnHeight = 45;
    static constexpr int kActionBtnSpacing = 40;

    // Colors
    static constexpr COLORREF kColorLightBrown = RGB(210, 180, 140);
    static constexpr COLORREF kColorDarkBrown = RGB(160, 82, 45);
    static constexpr COLORREF kColorLightGreen = RGB(173, 255, 47);
    static constexpr COLORREF kColorDarkGreen = RGB(107, 142, 35);
    static constexpr COLORREF kColorSelection = RGB(255, 165, 0);
    static constexpr COLORREF kListHighlightColor = RGB(200, 220, 255);

    // -------------------------------------------------------------------------
    // Lifecycle
    // -------------------------------------------------------------------------

    GameRenderer();
    ~GameRenderer();

    // Initializes the graphics window.
    void Initialize();

    // -------------------------------------------------------------------------
    // Rendering Control
    // -------------------------------------------------------------------------

    void BeginRender();
    void EndRender();

    // -------------------------------------------------------------------------
    // Drawing Methods
    // -------------------------------------------------------------------------

    void DrawMenu();
    
    // Draws the mode select menu, highlighting the active mode.
    void DrawModeSelectMenu(int current_mode);
    
    void DrawPaused();
    void DrawGameOver(const GameModel& model);

    void DrawSaving(const std::vector<std::string>& files,
                    const std::string& input_text,
                    int selected_index,
                    bool is_file_valid,
                    int page_index);

    void DrawLoading(const std::vector<std::string>& files,
                     int selected_index,
                     int page_index);

    void DrawRenaming(const std::vector<std::string>& files,
                      const std::string& input_text,
                      int selected_index,
                      int page_index);

    /**
     * @brief Draws the active game board, pieces, and highlights.
     * @param model Current game state.
     * @param selected_amazon Pointer to selected amazon (if any).
     * @param highlighted_move_targets Valid move destinations.
     * @param highlighted_arrow_targets Valid arrow targets.
     */
    void DrawGame(const GameModel& model,
                  const Coordinate* selected_amazon = nullptr,
                  const std::vector<Coordinate>& highlighted_move_targets = {},
                  const std::vector<Coordinate>& highlighted_arrow_targets = {});

    // -------------------------------------------------------------------------
    // Input Helpers (Hit Testing)
    // -------------------------------------------------------------------------

    // Converts screen pixel to logical board coordinate.
    bool PixelToLogical(int x_pixel, int y_pixel, Coordinate* out_coord) const;

    // Hit-testing methods returning the button index or -1.
    int GetMenuButtonIndex(int x, int y) const;
    int GetPlayingButtonIndex(int x, int y) const;
    int GetModeSelectButtonIndex(int x, int y) const;
    int GetPausedButtonIndex(int x, int y) const;
    int GetGameOverButtonIndex(int x, int y) const;
    int GetSaveLoadListIndex(int x, int y, int total_files, int page_index) const;
    int GetPageControlIndex(int x, int y) const;
    int GetSaveButtonIndex(int x, int y) const;
    int GetLoadButtonIndex(int x, int y) const;

 private:
    // Internal helper to draw a generic button.
    void DrawButton(const Button& btn, COLORREF text_color, COLORREF fill_color,
                    COLORREF border_color, int font_size);

    void DrawCell(int row, int col, CellState state) const;
    void DrawBoard();
    void DrawHighLight(const Coordinate& coord, COLORREF color) const;

    void DrawFileList(const std::vector<std::string>& files, int selected_index, int page_index);
    void DrawPageControls(int current_page, int total_pages);
    void DrawInputBox(const TCHAR* label, const std::string& text, bool is_valid);

    void SetAntialiasedTextStyle();
};

#endif  // GAME_RENDERER_H_