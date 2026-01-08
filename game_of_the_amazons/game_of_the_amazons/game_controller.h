#ifndef GAME_CONTROLLER_H_
#define GAME_CONTROLLER_H_

#include <graphics.h>
#include <chrono>
#include <vector>
#include <string>

#include "ai_engine.h"
#include "game_model.h"
#include "game_renderer.h"

// Manages the main game loop, user input, state transitions, and AI integration.
class GameController {
 public:
    // High-level program states.
    enum ProgramState {
        kMenu,
        kModeSelect,
        kPlaying,
        kPaused,
        kGameOver,
        kSaving,
        kLoading,
        kRenaming
    };

    // Sub-states for the 3-step move process (Select Amazon -> Move -> Shoot).
    enum MoveSubState {
        kSelectingAmazon,
        kSelectingMoveTarget,
        kSelectingArrowTarget
    };

    // Sub-states for AI turn execution (animation timing).
    enum AIMoveState {
        kAI_Idle,
        kAI_MovingAmazon,
        kAI_ShootingArrow,
        kAI_Done
    };

    // Game configuration modes.
    enum GameMode {
        kPlayerVsPlayer = 0,
        kPlayerVsAIBlack = 1,
        kPlayerVsAIWhite = 2,
    };

    GameController();

    // Starts the main game loop.
    void Run();

 private:
    // -------------------------------------------------------------------------
    // Logic & Input Handling
    // -------------------------------------------------------------------------

    // Processes input messages (mouse/key) and dispatches to handlers.
    void HandleInput();

    // Manages the AI logic state machine during AI turns.
    // Returns true if AI performed an action/update this frame.
    bool HandleAITurn();

    // Updates potential move/arrow targets for rendering highlights.
    void UpdateHighlights();

    // Checks win conditions and transitions to Game Over if met.
    void CheckForGameOver();

    // -------------------------------------------------------------------------
    // Input Handlers (Specific States)
    // -------------------------------------------------------------------------

    void HandleMenuStateButtonClick(int x, int y);
    void HandleModeSelectButtonClick(int x, int y);

    // Handles clicks on the board during gameplay.
    void HandlePlayingStateClick(const Coordinate& coord);

    // -------------------------------------------------------------------------
    // Rendering
    // -------------------------------------------------------------------------

    void Render();

    // -------------------------------------------------------------------------
    // Persistence Helpers
    // -------------------------------------------------------------------------

    void EnterSavingState();
    void EnterLoadingState();
    void EnterRenamingState();

    void HandleSavingInput(const ExMessage& msg);
    void HandleLoadingInput(const ExMessage& msg);
    void HandleRenamingInput(const ExMessage& msg);

    std::string FormatCurrentTime();
    bool IsFilenameValid(const std::string& filename) const;
    void RefreshFileList();

    // -------------------------------------------------------------------------
    // Member Variables
    // -------------------------------------------------------------------------

    GameModel game_model_;
    GameRenderer game_renderer_;
    AIEngine ai_engine_;

    ProgramState current_state_;
    MoveSubState move_sub_state_;
    GameMode current_game_mode_;

    AIMoveState ai_move_state_;
    Move current_ai_move_;

    // Intermediate move data (Start -> End -> Arrow)
    Coordinate current_start_pos_;
    Coordinate current_end_pos_;

    std::vector<Coordinate> current_move_targets_;
    std::vector<Coordinate> current_arrow_targets_;

    // Persistence Data
    std::vector<std::string> save_files_;
    std::string current_filename_input_;
    int selected_file_index_ = -1;
    int current_page_ = 0;
    std::chrono::system_clock::time_point current_save_time_; // Seemingly unused in .cpp

    // Input Debouncing
    std::chrono::time_point<std::chrono::high_resolution_clock> last_click_time_;
    static constexpr int kClickDebounceMs = 200;
};

#endif  // GAME_CONTROLLER_H_