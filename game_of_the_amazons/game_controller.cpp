#include "game_controller.h"

#include <cctype>
#include <ctime>
#include <iomanip>
#include <iostream>
#include <sstream>
#include <windows.h>

// -----------------------------------------------------------------------------
// Internal Helpers & Constants (Anonymous Namespace)
// -----------------------------------------------------------------------------

namespace {

// AI Configuration
constexpr int kAIPlayerId = kWhiteAmazon; // Default for PvAI_Black
constexpr int kAITimeLimitMs = 1000;
constexpr int kAIDrawDelayMs = 250;

// Helper to determine which player ID is controlled by AI.
int GetAIPlayerId(GameController::GameMode mode) {
    if (mode == GameController::kPlayerVsAIBlack) return kBlackAmazon;
    if (mode == GameController::kPlayerVsAIWhite) return kWhiteAmazon;
    return kEmpty;
}

// Helper to check if point is in rect (Duplicate of Renderer logic, but local here)
bool IsPointInRect(int x, int y, int x1, int y1, int x2, int y2) {
    return (x >= x1 && x <= x2 && y >= y1 && y <= y2);
}

}  // namespace

// -----------------------------------------------------------------------------
// Constructor & Main Loop
// -----------------------------------------------------------------------------

GameController::GameController() {
    game_model_.InitializeBoard();
    game_renderer_.Initialize();

    current_state_ = kMenu;
    move_sub_state_ = kSelectingAmazon;
    current_game_mode_ = kPlayerVsAIWhite;

    ai_move_state_ = kAI_Idle;
    last_click_time_ = std::chrono::high_resolution_clock::now();
}

void GameController::Run() {
    while (true) {
        HandleInput();

        if (current_state_ == kPlaying) {
            HandleAITurn();
        }

        Render();
        Sleep(16); // Cap at ~60 FPS

        if (GetAsyncKeyState(VK_ESCAPE) & 0x8000) {
            break;
        }
    }
}

// -----------------------------------------------------------------------------
// AI Logic
// -----------------------------------------------------------------------------

bool GameController::HandleAITurn() {
    int ai_id = GetAIPlayerId(current_game_mode_);
    bool is_ai_turn = (game_model_.GetCurrentPlayer() == ai_id);
    bool is_ai_acting = (ai_move_state_ != kAI_Idle);

    if (ai_id == kEmpty || (!is_ai_turn && !is_ai_acting)) {
        return false;
    }

    bool handled = false;

    switch (ai_move_state_) {
        case kAI_Idle: {
            if (move_sub_state_ != kSelectingAmazon) break;

            std::cout << "AI is preparing to make a move...\n";
            current_ai_move_ = ai_engine_.FindBestMove(game_model_, kAITimeLimitMs);

            // Safety check: if AI returned invalid move
            if (current_ai_move_.GetStartPos().row == -1) {
                CheckForGameOver();
                return false;
            }

            ai_move_state_ = kAI_MovingAmazon;
            Render(); // Force render to show state change
            handled = true;
            break;
        }

        case kAI_MovingAmazon: {
            game_model_.TryExecuteAmazonMove(current_ai_move_.GetStartPos(), current_ai_move_.GetEndPos());
            Sleep(kAIDrawDelayMs);
            Render();
            ai_move_state_ = kAI_ShootingArrow;
            handled = true;
            break;
        }

        case kAI_ShootingArrow: {
            game_model_.TryExecuteArrowMove(current_ai_move_.GetEndPos(), current_ai_move_.GetArrowPos());
            Sleep(kAIDrawDelayMs);
            Render();
            ai_move_state_ = kAI_Done;
            handled = true;
            break;
        }

        case kAI_Done: {
            CheckForGameOver();
            ai_move_state_ = kAI_Idle;
            move_sub_state_ = kSelectingAmazon;
            current_ai_move_ = { {-1, -1}, {-1, -1}, {-1, -1} };
            UpdateHighlights();
            handled = true;
            break;
        }
        default: break;
    }

    return handled;
}

// -----------------------------------------------------------------------------
// Input Handling
// -----------------------------------------------------------------------------

void GameController::HandleInput() {
    ExMessage msg;
    int ai_id = GetAIPlayerId(current_game_mode_);

    // Debounce check
    auto current_time = std::chrono::high_resolution_clock::now();
    auto elapsed_ms = std::chrono::duration_cast<std::chrono::milliseconds>(
        current_time - last_click_time_).count();

    while (peekmessage(&msg, EM_MOUSE | EM_KEY | EM_CHAR)) {
        if (msg.message == WM_CHAR) {
            // Handle Text Input for Persistence States
            if (current_state_ == kSaving || current_state_ == kLoading || current_state_ == kRenaming) {
                char input_char = (char)msg.vkcode;

                if (input_char == 0x08) { // Backspace
                    if (!current_filename_input_.empty()) {
                        current_filename_input_.pop_back();
                    }
                } else if (input_char == 0x0D) { // Enter
                    // Simulate a click on the Save button
                    ExMessage virtual_click_msg = msg;
                    virtual_click_msg.message = WM_LBUTTONDOWN;
                    virtual_click_msg.x = GameRenderer::kListX + GameRenderer::kActionBtnWidth / 2;
                    virtual_click_msg.y = GameRenderer::kActionBtnY + GameRenderer::kButtonHeight / 2;

                    if (current_state_ == kSaving) {
                        HandleSavingInput(virtual_click_msg);
                    }
                } else if (input_char >= 32 && current_filename_input_.length() < 30) {
                    if (isalnum((unsigned char)input_char) || input_char == '_' || input_char == '-') {
                         current_filename_input_ += input_char;
                    }
                }
                continue;
            }
        } else if (msg.message == WM_LBUTTONDOWN) {
            if (elapsed_ms < kClickDebounceMs) {
                continue;
            }

            last_click_time_ = current_time;
            bool click_handled = false;

            switch (current_state_) {
                case kMenu:
                    HandleMenuStateButtonClick(msg.x, msg.y);
                    click_handled = true;
                    break;

                case kPlaying: {
                    // Check UI buttons first
                    int btn_idx = game_renderer_.GetPlayingButtonIndex(msg.x, msg.y);
                    if (btn_idx == 0) { // Pause
                        current_state_ = kPaused;
                        std::cout << "Game Paused.\n";
                        click_handled = true;
                    }

                    // Handle Board Clicks (only if human turn)
                    if (!click_handled && game_model_.GetCurrentPlayer() != ai_id) {
                        Coordinate coord;
                        if (game_renderer_.PixelToLogical(msg.x, msg.y, &coord)) {
                            HandlePlayingStateClick(coord);
                            click_handled = true;
                        }
                    }
                    break;
                }

                case kPaused: {
                    int btn_idx = game_renderer_.GetPausedButtonIndex(msg.x, msg.y);
                    if (btn_idx != -1) {
                        switch (btn_idx) {
                            case 0: // Resume
                                current_state_ = kPlaying;
                                game_renderer_.BeginRender();
                                break;
                            case 1: // Save
                                EnterSavingState();
                                break;
                            case 2: // Main Menu
                                current_state_ = kMenu;
                                game_model_.InitializeBoard();
                                break;
                        }
                        click_handled = true;
                    }
                    break;
                }

                case kModeSelect:
                    HandleModeSelectButtonClick(msg.x, msg.y);
                    click_handled = true;
                    break;

                case kGameOver: {
                    int btn_idx = game_renderer_.GetGameOverButtonIndex(msg.x, msg.y);
                    if (btn_idx == 0) {
                        current_state_ = kMenu;
                        game_model_.InitializeBoard();
                    } else if (btn_idx == 1) {
                        EnterSavingState();
                    }
                    click_handled = true;
                    break;
                }

                case kSaving:
                    HandleSavingInput(msg);
                    click_handled = true;
                    break;

                case kLoading:
                    HandleLoadingInput(msg);
                    click_handled = true;
                    break;

                case kRenaming:
                    HandleRenamingInput(msg);
                    click_handled = true;
                    break;
            }

            if (click_handled) {
                last_click_time_ = current_time;
            }
        }
    }
}

// -----------------------------------------------------------------------------
// UI Event Handlers
// -----------------------------------------------------------------------------

void GameController::HandleMenuStateButtonClick(int x, int y) {
    int button_index = game_renderer_.GetMenuButtonIndex(x, y);
    switch (button_index) {
        case 0: // New Game
            game_model_.InitializeBoard();
            current_state_ = kPlaying;
            move_sub_state_ = kSelectingAmazon;
            UpdateHighlights();
            Render();
            std::cout << "Starting new game.\n";
            break;
        case 1: // Load Game
            EnterLoadingState();
            break;
        case 2: // Mode Select
            current_state_ = kModeSelect;
            break;
        case 3: // Exit
            std::cout << "Exit button pressed.\n";
            game_renderer_.EndRender();
            exit(0);
            break;
    }
}

void GameController::HandleModeSelectButtonClick(int x, int y) {
    int button_index = game_renderer_.GetModeSelectButtonIndex(x, y);
    switch (button_index) {
        case 0: current_game_mode_ = kPlayerVsPlayer; break;
        case 1: current_game_mode_ = kPlayerVsAIBlack; break;
        case 2: current_game_mode_ = kPlayerVsAIWhite; break;
        case 3: current_state_ = kMenu; break; // Back
        default: return;
    }
    std::cout << "Game Mode Set: " << current_game_mode_ << "\n";
}

void GameController::HandlePlayingStateClick(const Coordinate& coord) {
    CellState cell_state = game_model_.GetCellState(coord.row, coord.col);
    int current_player_id = game_model_.GetCurrentPlayer();

    switch (move_sub_state_) {
        case kSelectingAmazon: {
            if (cell_state == current_player_id) {
                current_start_pos_ = coord;
                move_sub_state_ = kSelectingMoveTarget;
                UpdateHighlights();
                std::cout << "Selected Amazon at (" << coord.row << "," << coord.col << ")\n";
            }
            break;
        }

        case kSelectingMoveTarget: {
            bool is_valid = false;
            for (const auto& t : current_move_targets_) {
                if (t == coord) { is_valid = true; break; }
            }

            if (is_valid) {
                current_end_pos_ = coord;
                if (game_model_.TryExecuteAmazonMove(current_start_pos_, current_end_pos_)) {
                    move_sub_state_ = kSelectingArrowTarget;
                    UpdateHighlights();
                    Render();
                }
            } else {
                // Cancel selection
                move_sub_state_ = kSelectingAmazon;
                current_start_pos_ = {-1, -1};
                UpdateHighlights();
            }
            break;
        }

        case kSelectingArrowTarget: {
            bool is_valid = false;
            for (const auto& t : current_arrow_targets_) {
                if (t == coord) { is_valid = true; break; }
            }

            if (is_valid) {
                if (game_model_.TryExecuteArrowMove(current_end_pos_, coord)) {
                    CheckForGameOver();
                    move_sub_state_ = kSelectingAmazon;
                    current_start_pos_ = {-1, -1};
                    current_end_pos_ = {-1, -1};
                    UpdateHighlights();
                    Render();
                    std::cout << "Turn complete.\n";
                } else {
                    // Rollback if execution failed
                    game_model_.UndoLastMove();
                    move_sub_state_ = kSelectingAmazon;
                    UpdateHighlights();
                }
            } else {
                // Invalid arrow target: Cancel entire move
                // Note: Assuming TryExecuteAmazonMove logic handles rollback state internally via model or just re-evals.
                // The original logic calls TryExecuteAmazonMove reversed to rollback visualization if needed,
                // but since UndoLastMove exists, relying on model state consistency is better if supported.
                // Sticking to original logic:
                game_model_.TryExecuteAmazonMove(current_end_pos_, current_start_pos_);
                move_sub_state_ = kSelectingAmazon;
                current_start_pos_ = {-1, -1};
                current_end_pos_ = {-1, -1};
                UpdateHighlights();
                std::cout << "Invalid arrow target. Move cancelled.\n";
            }
            break;
        }
    }
}

// -----------------------------------------------------------------------------
// Persistence Handlers
// -----------------------------------------------------------------------------

std::string GameController::FormatCurrentTime() {
    auto now = std::chrono::system_clock::to_time_t(std::chrono::system_clock::now());
    struct tm tm_buf;
    localtime_s(&tm_buf, &now);

    std::stringstream ss;
    ss << std::put_time(&tm_buf, "%Y%m%d_%H%M%S");
    return ss.str();
}

void GameController::RefreshFileList() {
    save_files_ = game_model_.ListSaveFiles();
    int total_pages = (save_files_.size() + GameRenderer::kItemsPerPage - 1) / GameRenderer::kItemsPerPage;
    if (total_pages == 0) total_pages = 1;

    if (current_page_ >= total_pages) current_page_ = total_pages - 1;
    if (current_page_ < 0) current_page_ = 0;
}

void GameController::EnterSavingState() {
    current_state_ = kSaving;
    current_filename_input_ = FormatCurrentTime();
    selected_file_index_ = -1;
    current_page_ = 0;
    RefreshFileList();
}

void GameController::EnterLoadingState() {
    current_state_ = kLoading;
    current_filename_input_ = "";
    selected_file_index_ = -1;
    current_page_ = 0;
    RefreshFileList();
}

void GameController::EnterRenamingState() {
    if (selected_file_index_ == -1) return;
    current_state_ = kRenaming;
    current_filename_input_ = save_files_[selected_file_index_];
}

bool GameController::IsFilenameValid(const std::string& filename) const {
    if (filename.empty()) return false;
    const std::string illegal_chars = "/\\:*?\"<>|";
    return filename.find_first_of(illegal_chars) == std::string::npos;
}

void GameController::HandleSavingInput(const ExMessage& msg) {
    // 1. Pagination
    int page_res = game_renderer_.GetPageControlIndex(msg.x, msg.y);
    if (page_res == 0) {
        if (current_page_ > 0) current_page_--;
        return;
    }
    if (page_res == 1) {
        int total = (save_files_.size() + GameRenderer::kItemsPerPage - 1) / GameRenderer::kItemsPerPage;
        if (current_page_ < total - 1) current_page_++;
        return;
    }

    // 2. Buttons
    int btn = game_renderer_.GetSaveButtonIndex(msg.x, msg.y);
    if (btn == 0) { // SAVE
        if (!IsFilenameValid(current_filename_input_)) return;
        game_model_.SaveGame(current_filename_input_);
        current_state_ = kPaused;
    } else if (btn == 1) { // BACK
        current_state_ = kPaused;
    }
}

void GameController::HandleLoadingInput(const ExMessage& msg) {
    // 1. List Selection
    int file_idx = game_renderer_.GetSaveLoadListIndex(msg.x, msg.y, save_files_.size(), current_page_);
    if (file_idx != -1) {
        selected_file_index_ = file_idx;
        return;
    }

    // 2. Pagination
    int page_res = game_renderer_.GetPageControlIndex(msg.x, msg.y);
    int total = (save_files_.size() + GameRenderer::kItemsPerPage - 1) / GameRenderer::kItemsPerPage;
    if (page_res == 0 && current_page_ > 0) current_page_--;
    if (page_res == 1 && current_page_ < total - 1) current_page_++;

    // 3. Action Buttons
    int btn = game_renderer_.GetLoadButtonIndex(msg.x, msg.y);
    if (btn == 3) { // BACK
        current_state_ = kMenu;
        return;
    }

    if (selected_file_index_ == -1) return;

    if (btn == 0) { // LOAD
        if (game_model_.LoadGame(save_files_[selected_file_index_])) {
            current_state_ = kPlaying;
        }
    } else if (btn == 1) { // RENAME
        EnterRenamingState();
    } else if (btn == 2) { // DELETE
        game_model_.DeleteSaveFile(save_files_[selected_file_index_]);
        RefreshFileList();
        selected_file_index_ = -1;
    }
}

void GameController::HandleRenamingInput(const ExMessage& msg) {
    // Using Renderer constants for hit detection
    if (IsPointInRect(msg.x, msg.y, GameRenderer::kListX, GameRenderer::kActionBtnY,
                      GameRenderer::kListX + GameRenderer::kActionBtnWidth, GameRenderer::kActionBtnY + GameRenderer::kActionBtnHeight)) {
        // CONFIRM
        if (IsFilenameValid(current_filename_input_)) {
            std::string old_name = save_files_[selected_file_index_];
            game_model_.RenameSaveFile(old_name, current_filename_input_);
            EnterLoadingState();
        }
    } else if (IsPointInRect(msg.x, msg.y, GameRenderer::kListX + GameRenderer::kActionBtnWidth + GameRenderer::kActionBtnSpacing,
                             GameRenderer::kActionBtnY,
                             GameRenderer::kListX + 2 * GameRenderer::kActionBtnWidth + GameRenderer::kActionBtnSpacing,
                             GameRenderer::kActionBtnY + GameRenderer::kActionBtnHeight)) {
        // CANCEL
        EnterLoadingState();
    }
}

void GameController::UpdateHighlights() {
    current_move_targets_.clear();
    current_arrow_targets_.clear();

    if (current_state_ != kPlaying) return;

    if (move_sub_state_ == kSelectingMoveTarget) {
        current_move_targets_ = game_model_.GetAmazonTargets(current_start_pos_);
    } else if (move_sub_state_ == kSelectingArrowTarget) {
        current_arrow_targets_ = game_model_.GetArrowTargets(current_end_pos_);
    }
}

void GameController::CheckForGameOver() {
    if (game_model_.IsGameOver()) {
        current_state_ = kGameOver;
        int loser_id = game_model_.GetCurrentPlayer();
        std::cout << "Game Over. Winner: "
                  << (loser_id == kWhiteAmazon ? "Black" : "White") << "\n";
    }
}

// -----------------------------------------------------------------------------
// Rendering
// -----------------------------------------------------------------------------

void GameController::Render() {
    game_renderer_.BeginRender();

    switch (current_state_) {
        case kMenu:
            game_renderer_.DrawMenu();
            break;
        case kModeSelect:
            game_renderer_.DrawModeSelectMenu(current_game_mode_);
            break;
        case kPaused:
            game_renderer_.DrawPaused();
            break;
        case kGameOver:
            game_renderer_.DrawGameOver(game_model_);
            break;
        case kPlaying: {
            const Coordinate* selected = nullptr;
            if (move_sub_state_ == kSelectingMoveTarget) selected = &current_start_pos_;
            else if (move_sub_state_ == kSelectingArrowTarget) selected = &current_end_pos_;

            game_renderer_.DrawGame(game_model_, selected,
                                    current_move_targets_, current_arrow_targets_);
            break;
        }
        case kSaving:
            game_renderer_.DrawSaving(save_files_, current_filename_input_, selected_file_index_,
                                      IsFilenameValid(current_filename_input_), current_page_);
            break;
        case kLoading:
            game_renderer_.DrawLoading(save_files_, selected_file_index_, current_page_);
            break;
        case kRenaming:
            game_renderer_.DrawRenaming(save_files_, current_filename_input_, selected_file_index_, current_page_);
            break;
    }

    game_renderer_.EndRender();
}