#include "game_renderer.h"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <iostream>
#include <tchar.h>
#include <windows.h>

#include "game_model.h"

// -----------------------------------------------------------------------------
// Internal Helpers & Button Definitions (Anonymous Namespace)
// -----------------------------------------------------------------------------

namespace {

// Helper to calculate starting Y for a centered vertical menu.
constexpr int CalculateMenuStartY(int button_count) {
    int total_height = button_count * GameRenderer::kButtonHeight +
                       (button_count - 1) * GameRenderer::kButtonSpacing;
    return GameRenderer::kCenterY - total_height / 2;
}

// Calculates the pixel center of a logical board coordinate.
void LogicalToPixelCenter(int row, int col, int* out_x, int* out_y) {
    *out_x = GameRenderer::kBoardXStart + col * GameRenderer::kCellSizePx + GameRenderer::kCellSizePx / 2;
    *out_y = GameRenderer::kBoardYStart + row * GameRenderer::kCellSizePx + GameRenderer::kCellSizePx / 2;
}

// Helper to check if a point is within a rectangle.
bool IsPointInRect(int x, int y, int x1, int y1, int x2, int y2) {
    return (x >= x1 && x <= x2 && y >= y1 && y <= y2);
}

// Helper to check if a point is within a button.
bool IsPointInButton(int x, int y, const Button& btn) {
    return IsPointInRect(x, y, btn.x1, btn.y1, btn.x2, btn.y2);
}

// Generic button index finder.
int GetButtonIndex(int x, int y, const Button* buttons, int count) {
    for (int i = 0; i < count; ++i) {
        if (IsPointInButton(x, y, buttons[i])) {
            return i;
        }
    }
    return -1;
}

// --- Button Configurations ---

// Main Menu
constexpr int kMenuButtonCount = 4;
const int kMenuStartY = CalculateMenuStartY(kMenuButtonCount);

const Button kMenuButtons[kMenuButtonCount] = {
    {GameRenderer::kCenterX - GameRenderer::kButtonWidth / 2,
     kMenuStartY + 0 * (GameRenderer::kButtonHeight + GameRenderer::kButtonSpacing),
     GameRenderer::kCenterX + GameRenderer::kButtonWidth / 2,
     kMenuStartY + 0 * (GameRenderer::kButtonHeight + GameRenderer::kButtonSpacing) + GameRenderer::kButtonHeight,
     _T("开始游戏")},

    {GameRenderer::kCenterX - GameRenderer::kButtonWidth / 2,
     kMenuStartY + 1 * (GameRenderer::kButtonHeight + GameRenderer::kButtonSpacing),
     GameRenderer::kCenterX + GameRenderer::kButtonWidth / 2,
     kMenuStartY + 1 * (GameRenderer::kButtonHeight + GameRenderer::kButtonSpacing) + GameRenderer::kButtonHeight,
     _T("读取存档")},

    {GameRenderer::kCenterX - GameRenderer::kButtonWidth / 2,
     kMenuStartY + 2 * (GameRenderer::kButtonHeight + GameRenderer::kButtonSpacing),
     GameRenderer::kCenterX + GameRenderer::kButtonWidth / 2,
     kMenuStartY + 2 * (GameRenderer::kButtonHeight + GameRenderer::kButtonSpacing) + GameRenderer::kButtonHeight,
     _T("选择模式")},

    {GameRenderer::kCenterX - GameRenderer::kButtonWidth / 2,
     kMenuStartY + 3 * (GameRenderer::kButtonHeight + GameRenderer::kButtonSpacing),
     GameRenderer::kCenterX + GameRenderer::kButtonWidth / 2,
     kMenuStartY + 3 * (GameRenderer::kButtonHeight + GameRenderer::kButtonSpacing) + GameRenderer::kButtonHeight,
     _T("退出游戏")}
};

// Mode Select
constexpr int kModeSelectButtonCount = 4;
const int kModeSelectStartY = CalculateMenuStartY(kModeSelectButtonCount);

const Button kModeSelectButtons[kModeSelectButtonCount] = {
    {GameRenderer::kCenterX - GameRenderer::kButtonWidth / 2,
     kModeSelectStartY + 0 * (GameRenderer::kButtonHeight + GameRenderer::kButtonSpacing),
     GameRenderer::kCenterX + GameRenderer::kButtonWidth / 2,
     kModeSelectStartY + 0 * (GameRenderer::kButtonHeight + GameRenderer::kButtonSpacing) + GameRenderer::kButtonHeight,
     _T("双人模式")},

    {GameRenderer::kCenterX - GameRenderer::kButtonWidth / 2,
     kModeSelectStartY + 1 * (GameRenderer::kButtonHeight + GameRenderer::kButtonSpacing),
     GameRenderer::kCenterX + GameRenderer::kButtonWidth / 2,
     kModeSelectStartY + 1 * (GameRenderer::kButtonHeight + GameRenderer::kButtonSpacing) + GameRenderer::kButtonHeight,
     _T("AI 黑棋")},

    {GameRenderer::kCenterX - GameRenderer::kButtonWidth / 2,
     kModeSelectStartY + 2 * (GameRenderer::kButtonHeight + GameRenderer::kButtonSpacing),
     GameRenderer::kCenterX + GameRenderer::kButtonWidth / 2,
     kModeSelectStartY + 2 * (GameRenderer::kButtonHeight + GameRenderer::kButtonSpacing) + GameRenderer::kButtonHeight,
     _T("AI 白棋")},

    {GameRenderer::kCenterX - GameRenderer::kButtonWidth / 2,
     kModeSelectStartY + 3 * (GameRenderer::kButtonHeight + GameRenderer::kButtonSpacing),
     GameRenderer::kCenterX + GameRenderer::kButtonWidth / 2,
     kModeSelectStartY + 3 * (GameRenderer::kButtonHeight + GameRenderer::kButtonSpacing) + GameRenderer::kButtonHeight,
     _T("返回主菜单")}
};

// Playing (Pause)
constexpr int kPlayingButtonCount = 1;
constexpr int kPlayingButtonY = GameRenderer::kBoardYStart +
                                GameModel::kBoardSize * GameRenderer::kCellSizePx + 20;

const Button kPlayingButtons[kPlayingButtonCount] = {
    {GameRenderer::kBoardXStart, kPlayingButtonY,
     GameRenderer::kBoardXStart + GameRenderer::kButtonWidth, kPlayingButtonY + GameRenderer::kButtonHeight,
     _T("暂停游戏")}
};

// Paused Menu
constexpr int kPausedButtonCount = 3;
const Button kPausedButtons[kPausedButtonCount] = {
    {GameRenderer::kCenterX - GameRenderer::kButtonWidth / 2,
     kMenuStartY + 0 * (GameRenderer::kButtonHeight + GameRenderer::kButtonSpacing),
     GameRenderer::kCenterX + GameRenderer::kButtonWidth / 2,
     kMenuStartY + 0 * (GameRenderer::kButtonHeight + GameRenderer::kButtonSpacing) + GameRenderer::kButtonHeight,
     _T("继续游戏")},

    {GameRenderer::kCenterX - GameRenderer::kButtonWidth / 2,
     kMenuStartY + 1 * (GameRenderer::kButtonHeight + GameRenderer::kButtonSpacing),
     GameRenderer::kCenterX + GameRenderer::kButtonWidth / 2,
     kMenuStartY + 1 * (GameRenderer::kButtonHeight + GameRenderer::kButtonSpacing) + GameRenderer::kButtonHeight,
     _T("保存游戏")},

    {GameRenderer::kCenterX - GameRenderer::kButtonWidth / 2,
     kMenuStartY + 2 * (GameRenderer::kButtonHeight + GameRenderer::kButtonSpacing),
     GameRenderer::kCenterX + GameRenderer::kButtonWidth / 2,
     kMenuStartY + 2 * (GameRenderer::kButtonHeight + GameRenderer::kButtonSpacing) + GameRenderer::kButtonHeight,
     _T("返回主菜单")}
};

// Game Over Menu
constexpr int kGameOverButtonCount = 2;
constexpr int kGameOverStartY = GameRenderer::kCenterY + 100;

const Button kGameOverButtons[kGameOverButtonCount] = {
    {GameRenderer::kCenterX - GameRenderer::kButtonWidth / 2,
     kGameOverStartY + 0 * (GameRenderer::kButtonHeight + GameRenderer::kButtonSpacing),
     GameRenderer::kCenterX + GameRenderer::kButtonWidth / 2,
     kGameOverStartY + 0 * (GameRenderer::kButtonHeight + GameRenderer::kButtonSpacing) + GameRenderer::kButtonHeight,
     _T("返回菜单")},

    {GameRenderer::kCenterX - GameRenderer::kButtonWidth / 2,
     kGameOverStartY + 1 * (GameRenderer::kButtonHeight + GameRenderer::kButtonSpacing),
     GameRenderer::kCenterX + GameRenderer::kButtonWidth / 2,
     kGameOverStartY + 1 * (GameRenderer::kButtonHeight + GameRenderer::kButtonSpacing) + GameRenderer::kButtonHeight,
     _T("保存存档")}
};

// Pagination Controls
const Button kPagePrevBtn = {
    GameRenderer::kListX,
    GameRenderer::kPageCtrlY,
    GameRenderer::kListX + GameRenderer::kPageBtnWidth,
    GameRenderer::kPageCtrlY + GameRenderer::kPageBtnHeight,
    _T("上一页")
};

const Button kPageNextBtn = {
    GameRenderer::kListX + GameRenderer::kListWidth - GameRenderer::kPageBtnWidth,
    GameRenderer::kPageCtrlY,
    GameRenderer::kListX + GameRenderer::kListWidth,
    GameRenderer::kPageCtrlY + GameRenderer::kPageBtnHeight,
    _T("下一页")
};

// Save Menu Buttons
constexpr int kSaveActionButtonCount = 2;

const Button kSaveActionButtons[kSaveActionButtonCount] = {
    {GameRenderer::kListX,
     GameRenderer::kActionBtnY,
     GameRenderer::kListX + GameRenderer::kActionBtnWidth,
     GameRenderer::kActionBtnY + GameRenderer::kActionBtnHeight,
     _T("存档")},

    {GameRenderer::kListX + GameRenderer::kActionBtnWidth + GameRenderer::kActionBtnSpacing,
     GameRenderer::kActionBtnY,
     GameRenderer::kListX + 2 * GameRenderer::kActionBtnWidth + GameRenderer::kActionBtnSpacing,
     GameRenderer::kActionBtnY + GameRenderer::kActionBtnHeight,
     _T("返回")}
};

// Load Menu Buttons
constexpr int kLoadButtonCount = 4;
const int kLoadRow2Y = GameRenderer::kActionBtnY + GameRenderer::kActionBtnHeight + 15;

const Button kLoadActionButtons[kLoadButtonCount] = {
    {GameRenderer::kListX,
     GameRenderer::kActionBtnY,
     GameRenderer::kListX + GameRenderer::kActionBtnWidth,
     GameRenderer::kActionBtnY + GameRenderer::kActionBtnHeight,
     _T("读取")},

    {GameRenderer::kListX + GameRenderer::kActionBtnWidth + GameRenderer::kActionBtnSpacing,
     GameRenderer::kActionBtnY,
     GameRenderer::kListX + 2 * GameRenderer::kActionBtnWidth + GameRenderer::kActionBtnSpacing,
     GameRenderer::kActionBtnY + GameRenderer::kActionBtnHeight,
     _T("重命名")},

    {GameRenderer::kListX,
     kLoadRow2Y,
     GameRenderer::kListX + GameRenderer::kActionBtnWidth,
     kLoadRow2Y + GameRenderer::kActionBtnHeight,
     _T("删除")},

    {GameRenderer::kListX + GameRenderer::kActionBtnWidth + GameRenderer::kActionBtnSpacing,
     kLoadRow2Y,
     GameRenderer::kListX + 2 * GameRenderer::kActionBtnWidth + GameRenderer::kActionBtnSpacing,
     kLoadRow2Y + GameRenderer::kActionBtnHeight,
     _T("返回")}
};

}  // namespace

// -----------------------------------------------------------------------------
// Lifecycle
// -----------------------------------------------------------------------------

GameRenderer::GameRenderer() {}

GameRenderer::~GameRenderer() {
    closegraph();
}

void GameRenderer::Initialize() {
    initgraph(kWindowWidth, kWindowHeight, EW_SHOWCONSOLE);
    SetWindowText(::GetHWnd(), _T("亚马逊棋 - The Game of the Amazons"));
}

// -----------------------------------------------------------------------------
// Rendering Pipeline
// -----------------------------------------------------------------------------

void GameRenderer::BeginRender() {
    BeginBatchDraw();
    setbkcolor(RGB(240, 240, 240)); // Light grey
    cleardevice();
}

void GameRenderer::EndRender() {
    EndBatchDraw();
}

// -----------------------------------------------------------------------------
// Hit Testing
// -----------------------------------------------------------------------------

bool GameRenderer::PixelToLogical(int x_pixel, int y_pixel, Coordinate* out_coord) const {
    if (x_pixel < kBoardXStart || x_pixel >= kBoardXStart + GameModel::kBoardSize * kCellSizePx ||
        y_pixel < kBoardYStart || y_pixel >= kBoardYStart + GameModel::kBoardSize * kCellSizePx) {
        return false;
    }

    out_coord->col = (x_pixel - kBoardXStart) / kCellSizePx;
    out_coord->row = (y_pixel - kBoardYStart) / kCellSizePx;
    return true;
}

int GameRenderer::GetMenuButtonIndex(int x, int y) const {
    return GetButtonIndex(x, y, kMenuButtons, kMenuButtonCount);
}

int GameRenderer::GetPlayingButtonIndex(int x, int y) const {
    return GetButtonIndex(x, y, kPlayingButtons, kPlayingButtonCount);
}

int GameRenderer::GetPausedButtonIndex(int x, int y) const {
    return GetButtonIndex(x, y, kPausedButtons, kPausedButtonCount);
}

int GameRenderer::GetModeSelectButtonIndex(int x, int y) const {
    return GetButtonIndex(x, y, kModeSelectButtons, kModeSelectButtonCount);
}

int GameRenderer::GetGameOverButtonIndex(int x, int y) const {
    return GetButtonIndex(x, y, kGameOverButtons, kGameOverButtonCount);
}

int GameRenderer::GetSaveLoadListIndex(int x, int y, int total_files, int page_index) const {
    if (!IsPointInRect(x, y, kListX, kListY, kListX + kListWidth, kListY + kListHeight)) {
        return -1;
    }

    int rel_y = y - kListY;
    int idx_on_page = rel_y / kItemHeight;
    int actual_index = page_index * kItemsPerPage + idx_on_page;

    if (actual_index >= 0 && actual_index < total_files) {
        return actual_index;
    }
    return -1;
}

int GameRenderer::GetPageControlIndex(int x, int y) const {
    if (IsPointInButton(x, y, kPagePrevBtn)) return 0;
    if (IsPointInButton(x, y, kPageNextBtn)) return 1;
    return -1;
}

int GameRenderer::GetSaveButtonIndex(int x, int y) const {
    for (int i = 0; i < 2; ++i) {
        if (IsPointInButton(x, y, kSaveActionButtons[i])) return i;
    }
    return -1;
}

int GameRenderer::GetLoadButtonIndex(int x, int y) const {
    for (int i = 0; i < 4; ++i) {
        if (IsPointInButton(x, y, kLoadActionButtons[i])) return i;
    }
    return -1;
}

// -----------------------------------------------------------------------------
// Drawing Implementation
// -----------------------------------------------------------------------------

void GameRenderer::SetAntialiasedTextStyle() {
    LOGFONT f;
    gettextstyle(&f);
    f.lfQuality = ANTIALIASED_QUALITY;
    settextstyle(&f);
}

void GameRenderer::DrawButton(const Button& btn, COLORREF text_color, COLORREF fill_color,
                              COLORREF border_color, int font_size = 30) {
    setfillcolor(fill_color);
    setlinecolor(border_color);
    setlinestyle(PS_SOLID, 1);

    fillrectangle(btn.x1, btn.y1, btn.x2, btn.y2);
    rectangle(btn.x1, btn.y1, btn.x2, btn.y2);

    settextstyle(font_size, 0, _T("楷体"));
    SetAntialiasedTextStyle();
    settextcolor(text_color);
    setbkmode(TRANSPARENT);

    int text_w = textwidth(btn.text);
    int text_h = textheight(btn.text);
    int text_x = (btn.x1 + btn.x2 - text_w) / 2;
    int text_y = (btn.y1 + btn.y2 - text_h) / 2;

    outtextxy(text_x, text_y, btn.text);
}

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
            setfillcolor(BLUE);
            fillcircle(x_center, y_center, kCellSizePx / 3);
            break;
        default:
            break;
    }
}

void GameRenderer::DrawMenu() {
    cleardevice();

    settextstyle(30, 0, _T("楷体"));
    settextcolor(BLACK);
    setbkmode(TRANSPARENT);
    SetAntialiasedTextStyle();
    outtextxy(kCenterX - textwidth(_T("亚马逊棋")) / 2, kMenuStartY - 50, _T("亚马逊棋"));

    setlinecolor(BLACK);
    for (int i = 0; i < kMenuButtonCount; ++i) {
		DrawButton(kMenuButtons[i], BLACK, WHITE, BLACK);
    }
}

void GameRenderer::DrawModeSelectMenu(int current_mode) {
    cleardevice();

    settextstyle(30, 0, _T("楷体"));
    settextcolor(BLACK);
    setbkmode(TRANSPARENT);
    outtextxy(kCenterX - textwidth(_T("选择对战模式")) / 2, kModeSelectStartY - 50, _T("选择对战模式"));

    for (int i = 0; i < kModeSelectButtonCount; ++i) {
        COLORREF fill_color = WHITE;
        COLORREF text_color = BLACK;

        if (i == current_mode) {
            fill_color = RGB(0, 150, 0);
            text_color = WHITE;
        }

        DrawButton(kModeSelectButtons[i], text_color, fill_color, RGB(100, 100, 100));
    }
}

void GameRenderer::DrawPaused() {
    cleardevice();

    settextstyle(40, 0, _T("楷体"));
    settextcolor(BLACK);
    setbkmode(TRANSPARENT);

    const TCHAR* title = _T("游戏已暂停");
    outtextxy(kCenterX - textwidth(title) / 2, kMenuStartY - 80, title);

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

    for (int i = 0; i < kGameOverButtonCount; ++i) {
        COLORREF text_color = WHITE;
        COLORREF fill_color = RGB(150, 150, 150);
        COLORREF border_color = RGB(100, 100, 100);

        if (i == 1) {
            fill_color = RGB(10, 150, 10);
        }

        DrawButton(kGameOverButtons[i], text_color, fill_color, border_color);
    }
}

void GameRenderer::DrawGame(const GameModel& model,
                            const Coordinate* selected_amazon,
                            const std::vector<Coordinate>& highlighted_move_targets,
                            const std::vector<Coordinate>& highlighted_arrow_targets) {
    DrawBoard();

    // Draw target highlights
    for (const Coordinate& coord : highlighted_move_targets) {
        COLORREF color = ((coord.row + coord.col) % 2 == 0) ? kColorLightGreen : kColorDarkGreen;
        DrawHighLight(coord, color);
    }
    for (const Coordinate& coord : highlighted_arrow_targets) {
        COLORREF color = ((coord.row + coord.col) % 2 == 0) ? kColorLightGreen : kColorDarkGreen;
        DrawHighLight(coord, color);
    }

    // Draw selection
    if (selected_amazon) {
        DrawHighLight(*selected_amazon, kColorSelection);
        setfillcolor(kColorSelection);
        int x, y;
        LogicalToPixelCenter(selected_amazon->row, selected_amazon->col, &x, &y);
        setrop2(R2_MASKPEN);
        solidcircle(x, y, kCellSizePx / 3);
        setrop2(R2_COPYPEN);
    }

    // Draw pieces
    for (int i = 0; i < GameModel::kBoardSize; ++i) {
        for (int j = 0; j < GameModel::kBoardSize; ++j) {
            DrawCell(i, j, model.GetCellState(i, j));
        }
    }

    // Draw "Pause" button
    settextstyle(25, 0, _T("楷体"));
    for (int i = 0; i < kPlayingButtonCount; ++i) {
		DrawButton(kPlayingButtons[i], BLACK, WHITE, BLACK, 25);
    }

    // Draw Status Text
    const TCHAR* player_name = (model.GetCurrentPlayer() == kWhiteAmazon) ? _T("白方") : _T("黑方");
    TCHAR text_buffer[100];
    _stprintf_s(text_buffer, 100, _T("轮到%s行棋"), player_name);

    settextstyle(20, 0, _T("楷体"));
    SetAntialiasedTextStyle();
    outtextxy(GameRenderer::kBoardXStart, kPlayingButtonY + GameRenderer::kButtonHeight + 15, text_buffer);
}

void GameRenderer::DrawFileList(const std::vector<std::string>& files, int selected_index, int page_index) {
    setfillcolor(WHITE);
    setlinecolor(RGB(200, 200, 200));
    fillrectangle(kListX, kListY, kListX + kListWidth, kListY + kListHeight);
    rectangle(kListX, kListY, kListX + kListWidth, kListY + kListHeight);

    int start_idx = page_index * kItemsPerPage;
    int end_idx = (std::min)((int)files.size(), start_idx + kItemsPerPage);

    settextstyle(22, 0, _T("Consolas"));
	SetAntialiasedTextStyle();

    for (int i = start_idx; i < end_idx; ++i) {
        int relative_i = i - start_idx;
        int y = kListY + relative_i * kItemHeight;

        if (i == selected_index) {
            setfillcolor(kListHighlightColor);
            solidrectangle(kListX + 1, y + 1, kListX + kListWidth - 1, y + kItemHeight - 1);
        }

        settextcolor(BLACK);
        TCHAR buffer[128];
        size_t converted = 0;
        mbstowcs_s(&converted, buffer, files[i].c_str(), 128);
        outtextxy(kListX + 10, y + 8, buffer);

        setlinecolor(RGB(240, 240, 240));
        line(kListX, y + kItemHeight, kListX + kListWidth, y + kItemHeight);
    }
}

void GameRenderer::DrawPageControls(int current_page, int total_pages) {
    if (total_pages <= 1) return;

    DrawButton(kPagePrevBtn, BLACK, RGB(230, 230, 230), RGB(180, 180, 180), 20);
    DrawButton(kPageNextBtn, BLACK, RGB(230, 230, 230), RGB(180, 180, 180), 20);

    TCHAR page_text[32];
    _stprintf_s(page_text, _T("%d / %d"), current_page + 1, total_pages);
    settextcolor(BLACK);
    settextstyle(20, 0, _T("楷体"));
    SetAntialiasedTextStyle();
    int w = textwidth(page_text);
    outtextxy(kCenterX - w / 2, kPageCtrlY + 5, page_text);
}

void GameRenderer::DrawInputBox(const TCHAR* label, const std::string& text, bool is_valid) {
    settextcolor(BLACK);
    settextstyle(24, 0, _T("楷体"));
	SetAntialiasedTextStyle();
    outtextxy(kListX, kInputBoxY - 30, label);

    setfillcolor(WHITE);
    setlinecolor(is_valid ? RGB(100, 100, 100) : RED);
    setlinestyle(PS_SOLID, 2);
    fillrectangle(kListX, kInputBoxY, kListX + kListWidth, kInputBoxY + kInputBoxH);
    rectangle(kListX, kInputBoxY, kListX + kListWidth, kInputBoxY + kInputBoxH);

    TCHAR buffer[128];
    size_t converted;
    mbstowcs_s(&converted, buffer, text.c_str(), 128);
    settextcolor(BLACK);
	SetAntialiasedTextStyle();
    outtextxy(kListX + 10, kInputBoxY + 8, buffer);

    static int timer = 0;
    if ((++timer % 40) < 20) {
        int w = textwidth(buffer);
        line(kListX + 10 + w, kInputBoxY + 5, kListX + 10 + w, kInputBoxY + kInputBoxH - 5);
    }
}

void GameRenderer::DrawSaving(const std::vector<std::string>& files,
                              const std::string& input_text,
                              int selected_index,
                              bool is_valid,
                              int page_index) {
    settextcolor(BLACK);
    settextstyle(36, 0, _T("楷体"));
	SetAntialiasedTextStyle();
    outtextxy(kCenterX - textwidth(_T("保存游戏")) / 2, 40, _T("保存游戏"));

    int total_pages = (files.empty()) ? 1 : (files.size() + kItemsPerPage - 1) / kItemsPerPage;
    DrawFileList(files, -1, page_index);

    DrawInputBox(_T("请输入存档名:"), input_text, is_valid);

    DrawButton(kSaveActionButtons[0], WHITE, RGB(60, 180, 113), RGB(46, 139, 87));
    DrawButton(kSaveActionButtons[1], WHITE, RGB(128, 128, 128), RGB(105, 105, 105));
}

void GameRenderer::DrawLoading(const std::vector<std::string>& files,
                               int selected_index,
                               int page_index) {
    settextcolor(BLACK);
    settextstyle(36, 0, _T("楷体"));
    outtextxy(kCenterX - textwidth(_T("读取游戏")) / 2, 40, _T("读取游戏"));

    int total_pages = (files.empty()) ? 1 : (files.size() + kItemsPerPage - 1) / kItemsPerPage;
    DrawFileList(files, selected_index, page_index);
    DrawPageControls(page_index, total_pages);

    bool has_selection = (selected_index != -1);

    DrawButton(kLoadActionButtons[0], has_selection ? WHITE : RGB(200, 200, 200),
               has_selection ? RGB(70, 130, 180) : RGB(230, 230, 230), RGB(100, 100, 100));

    DrawButton(kLoadActionButtons[1], has_selection ? WHITE : RGB(200, 200, 200),
               has_selection ? RGB(255, 165, 0) : RGB(230, 230, 230), RGB(100, 100, 100));

    DrawButton(kLoadActionButtons[2], has_selection ? WHITE : RGB(200, 200, 200),
               has_selection ? RGB(220, 60, 60) : RGB(230, 230, 230), RGB(100, 100, 100));

    DrawButton(kLoadActionButtons[3], WHITE, RGB(128, 128, 128), RGB(105, 105, 105));
}

void GameRenderer::DrawRenaming(const std::vector<std::string>& files,
                                const std::string& input_text,
                                int selected_index,
                                int page_index) {
    DrawLoading(files, selected_index, page_index);

    // Clear bottom area for Rename UI (Input box overrides list controls)
    setfillcolor(RGB(240, 240, 240));
    // FIXME: Check if coordinates are correct (X to X+H?). Logic kept as requested.
    solidrectangle(kListX, kListY + kListHeight, kListX + kListWidth, kWindowHeight);

    DrawInputBox(_T(""), input_text, true);

    Button confirm = { kListX, kActionBtnY, kListX + kActionBtnWidth, kActionBtnY + kActionBtnHeight, _T("确认") };
    Button cancel = { kListX + kActionBtnWidth + kActionBtnSpacing, kActionBtnY, kListX + 2 * kActionBtnWidth + kActionBtnSpacing, kActionBtnY + kActionBtnHeight, _T("取消") };

    DrawButton(confirm, WHITE, RGB(60, 180, 113), BLACK);
    DrawButton(cancel, WHITE, RGB(180, 60, 60), BLACK);
}
