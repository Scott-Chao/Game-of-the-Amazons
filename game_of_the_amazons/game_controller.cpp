#include "game_controller.h"
#include <iostream>

// Constants controlling AI behavior and animation timing
constexpr int kAIPlayerId = kBlackAmazon;
constexpr int kAITimeLimitMs = 1500;
constexpr int kAIDrawDelayMs = 200;

// ----------------------------------------------------
// Helper Functions (internal)
// ----------------------------------------------------

// Return the player ID that the AI will control based on the selected game mode.
int GetAIPlayerId(GameController::GameMode mode) {
	if (mode == GameController::kPlayerVsAIBlack) {
		return kBlackAmazon;
	} else if (mode == GameController::kPlayerVsAIWhite) {
		return kWhiteAmazon;
	} else {
		return kEmpty;
	}
}

// ----------------------------------------------------
// Initialization & Main Loop
// ----------------------------------------------------

/**
 * @brief Constructor: Initializes the model and renderer, and sets the initial state to kMenu.
 */
GameController::GameController() {
	game_model_.InitializeBoard();
	game_renderer_.Initialize();
	current_state_ = kMenu;
	move_sub_state_ = kSelectingAmazon;
	current_game_mode_ = kPlayerVsAIBlack;
	ai_move_state_ = kAI_Idle;
	last_click_time_ = std::chrono::high_resolution_clock::now();
}

/**
 * @brief The main execution loop of the game. Handles continuous input, rendering, and exit conditions.
 */
void GameController::Run() {
	while (true) {
		HandleInput();

		if (current_state_ == kPlaying) {
			HandleAITurn();
		}

		Render();

		Sleep(16);

		// Check for ESC key press to exit the game
		if (GetAsyncKeyState(VK_ESCAPE) & 0x8000) {
			break;
		}
	}
}

// ----------------------------------------------------
// AI Turn Handling
// ----------------------------------------------------

/**
 * @brief Drive the AI's multi-step move process when it is the AI player's turn.
 * @return true if the AI performed any action this frame, false otherwise.
 */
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
			// Prepare AI move only when we are at the initial selection sub-state
			if (move_sub_state_ != kSelectingAmazon) {
				break;
			}

			std::cout << "AI is preparing to make a move...\n";

			current_ai_move_ = ai_engine_.FindBestMove(game_model_, kAITimeLimitMs);

			if (current_ai_move_.StartPos.row == -1) {
				// No move found -> game over check
				CheckForGameOver();
				return false;
			}

			ai_move_state_ = kAI_MovingAmazon;
			Render();
			handled = true;
			break;
		}
						
		case kAI_MovingAmazon: {
			// Execute the amazon relocation step and show it
			game_model_.TryExecuteAmazonMove(current_ai_move_.StartPos, current_ai_move_.EndPos);

			Sleep(kAIDrawDelayMs);
			Render();

			ai_move_state_ = kAI_ShootingArrow;
			handled = true;
			break;
		}

		case kAI_ShootingArrow: {
			// Execute the arrow shot step and show it
			game_model_.TryExecuteArrowMove(current_ai_move_.EndPos, current_ai_move_.ArrowPos);

			Sleep(kAIDrawDelayMs);
			Render();

			ai_move_state_ = kAI_Done;
			handled = true;
			break;
		}

		case kAI_Done: {
			// Finalize AI turn: reset sub-state and update highlights
			CheckForGameOver();

			ai_move_state_ = kAI_Idle;
			move_sub_state_ = kSelectingAmazon;
			current_ai_move_ = { {-1, -1}, {-1, -1}, {-1, -1} };
			UpdateHighlights();
			handled = true;
			break;
		}

		default:
			break;
	}

	return handled;
}

// ----------------------------------------------------
// Input Handling
// ----------------------------------------------------

/**
 * @brief Polls and processes all pending input messages (mouse clicks, key presses).
 */
void GameController::HandleInput() {
	ExMessage msg;
	int ai_id = GetAIPlayerId(current_game_mode_);

	auto current_time = std::chrono::high_resolution_clock::now();
	auto elapsed_ms = std::chrono::duration_cast<std::chrono::milliseconds>(
		current_time - last_click_time_
	).count();

	if (elapsed_ms < kClickDebounceMs) {
		while (peekmessage(&msg, EM_MOUSE | EM_KEY)) {}
		return;
	}

	// Consume all pending mouse / key messages
	while (peekmessage(&msg, EM_MOUSE | EM_KEY)) {
		if (msg.message == WM_LBUTTONDOWN) {
			bool click_handled = false;

			// Dispatch by program state

			switch (current_state_) {
				case kMenu:
					HandleMenuStateButtonClick(msg.x, msg.y);
					click_handled = true;
					break;

				case kPlaying: {
					int btn_idx = game_renderer_.GetPlayingButtonIndex(msg.x, msg.y);
					if (btn_idx == 0) {
						current_state_ = kPaused;
						std::cout << "Game Paused.\n";
						click_handled = true;
					}

					// Ignore human input when it's the AI's turn
					if (game_model_.GetCurrentPlayer() == ai_id) {
						break;
					}

					Coordinate coord;
					// Check if the click was on the board
					if (game_renderer_.PixelToLogical(msg.x, msg.y, &coord)) {
						HandlePlayingStateClick(coord);
						click_handled = true;
					}

					break;
				}

				case kPaused: {
					int btn_idx = game_renderer_.GetPausedButtonIndex(msg.x, msg.y);
					switch (btn_idx) {
						case 0:
							current_state_ = kPlaying;
							game_renderer_.BeginRender();
							click_handled = true;
							break;
						case 1:
							game_model_.SaveGame("amazons_save.dat");
							click_handled = true;
							break;
						case 2:
							current_state_ = kMenu;
							game_model_.InitializeBoard();
							click_handled = true;
							break;
					}
					break;
				}

				case kModeSelect: {
					HandleModeSelectButtonClick(msg.x, msg.y);
					click_handled = true;
					break;
				}

				case kGameOver: {
					int btn_idx = game_renderer_.GetGameOverButtonIndex(msg.x, msg.y);
					if (btn_idx == 0) {
						current_state_ = kMenu;
						game_model_.InitializeBoard();
						click_handled = true;
					}
					break;
				}
			}

			if (click_handled) {
				last_click_time_ = current_time;
				break;
			}
		}
	}
}

// ----------------------------------------------------
// UI Button Handlers (Menu / Playing / ModeSelect)
// ----------------------------------------------------

/**
 * @brief Handles mouse clicks when the program is in the kMenu state.
 */
void GameController::HandleMenuStateButtonClick(int x, int y) {
	int button_index = game_renderer_.GetMenuButtonIndex(x, y);

	switch (button_index) {
		case 0: { // New Game
			game_model_.InitializeBoard();
			current_state_ = kPlaying;
			move_sub_state_ = kSelectingAmazon;
			UpdateHighlights(); // Clear highlights
			std::cout << "Starting new game.\n";
			break;
		}

		case 1: { // Load Game
			if (game_model_.LoadGame("amazons_save.dat")) {
				current_state_ = kPlaying;
				move_sub_state_ = kSelectingAmazon;
				UpdateHighlights(); // Clear highlights
				std::cout << "Loaded saved game.\n";
			} else {
				std::cout << "Failed to load saved game.\n";
			}
			break;
		}

		case 2: {
			current_state_ = kModeSelect;
			std::cout << "Entering Mode Selection Menu.\n";
			break;
		}

		case 3: { // Exit Game (cannot exit directly, relies on ESC key in Run loop)
			std::cout << "Exit button pressed. Use ESC to terminate.\n";
			break;
		}

		default:
			break;
	}
}

/**
 * @brief Handles mode selection clicks.
 */
void GameController::HandleModeSelectButtonClick(int x, int y) {
	int button_index = game_renderer_.GetModeSelectButtonIndex(x, y);

	switch (button_index) {
		case 0: current_game_mode_ = kPlayerVsPlayer; break;
		case 1: current_game_mode_ = kPlayerVsAIBlack; break;
		case 2: current_game_mode_ = kPlayerVsAIWhite; break;
		case 3: break;
		default: return;
	}

	current_state_ = kMenu;
	std::cout << "Selected Game Mode: " << current_game_mode_ << ". Returning to Main Menu.\n";;
}

// ----------------------------------------------------
// Board Click Handling (Playing state)
// ----------------------------------------------------

/**
 * @brief Handles mouse clicks on the game board in the kPlaying state.
 * Implements the core 3-step move flow: select amazon -> select move target -> select arrow target.
 */
void GameController::HandlePlayingStateClick(const Coordinate& coord) {
	CellState cell_state = game_model_.GetCellState(coord.row, coord.col);
	int current_player_id = game_model_.GetCurrentPlayer();

	switch (move_sub_state_) {

		case kSelectingAmazon: {
			// Must select the current player's amazon
			if (cell_state == current_player_id) {
				current_start_pos_ = coord;
				move_sub_state_ = kSelectingMoveTarget;
				UpdateHighlights(); // Calculate and show legal move targets (D)
				std::cout << "-> Selected Amazon S at (" << coord.row << ", " << coord.col << ")\n";
			} else {
				std::cout << "-> Invalid Amazon selection at (" << coord.row << ", " << coord.col << ")\n";
			}
			break;
		}

		case kSelectingMoveTarget: {
			// Check if the clicked cell is a valid move target (D)
			bool is_valid_target = false;
			for (const auto& target : current_move_targets_) {
				if (target == coord) {
					is_valid_target = true;
					break;
				}
			}

			if (is_valid_target) {
				current_end_pos_ = coord;

				if (game_model_.TryExecuteAmazonMove(current_start_pos_, current_end_pos_)) {
					move_sub_state_ = kSelectingArrowTarget;
					UpdateHighlights(); // Calculate and show legal arrow targets (R)
					Render();
				}

				std::cout << "-> Selected Move Target D at (" << coord.row << ", " << coord.col << ")\n";
			} else if (coord == current_start_pos_) {
				// Clicking the start square S again cancels selection
				move_sub_state_ = kSelectingAmazon;
				current_start_pos_ = { -1, -1 };
				UpdateHighlights(); // Clear highlights
				std::cout << "-> Deselected Amazon S, back to Selecting Amazon state\n";
			} else {
				std::cout << "-> Invalid Move Target at (" << coord.row << ", " << coord.col << ")\n";
			}
			break;
		}

		case kSelectingArrowTarget: {
			// Check if the clicked cell is a valid arrow target (R)
			bool is_valid_arrow = false;
			for (const auto& target : current_arrow_targets_) {
				if (target == coord) {
					is_valid_arrow = true;
					break;
				}
			}

			if (is_valid_arrow) {
				Move final_move = {current_start_pos_, current_end_pos_, coord};

				// Execute the move through the GameModel
				if (game_model_.TryExecuteArrowMove(current_end_pos_, coord)) {
					CheckForGameOver();

					move_sub_state_ = kSelectingAmazon;
					current_start_pos_ = { -1, -1 };
					current_end_pos_ = { -1, -1 };
					UpdateHighlights(); // Clear highlights

					Render();

					// Reset state for the next player's turn
					std::cout << "-> Move executed successfully. Player switched.\n";
				} else {
					// This should theoretically not happen if UpdateHighlights() is correct,
					// but included for robustness.
					std::cout << "-> Internal error: Move execution failed.\n";

					game_model_.UndoLastMove();

					move_sub_state_ = kSelectingAmazon;
					current_start_pos_ = { -1, -1 };
					current_end_pos_ = { -1, -1 };
					UpdateHighlights();
				}
			} else {
				// Invalid arrow selection: cancel the entire move and return to select a new amazon
				game_model_.TryExecuteAmazonMove(current_end_pos_, current_start_pos_);
				std::cout << "-> Invalid Arrow Target R at (" << coord.row << ", " << coord.col << "). Cancelling move.\n";
				move_sub_state_ = kSelectingAmazon;
				current_start_pos_ = { -1, -1 };
				current_end_pos_ = { -1, -1 };
				UpdateHighlights(); // Clear highlights
			}
			break;
		}
	}
}

// ----------------------------------------------------
// State Update & Logic
// ----------------------------------------------------

/**
 * @brief Calculates and populates the current_move_targets_ or current_arrow_targets_ vectors based on the sub-state.
 * This determines which squares are highlighted for the user.
 */
void GameController::UpdateHighlights() {
	current_move_targets_.clear();
	current_arrow_targets_.clear();

	// Only update highlights when actively playing
	if (current_state_ != kPlaying) return;

	switch (move_sub_state_) {
		case kSelectingMoveTarget: {
			// Calculate legal move targets (D) for the selected amazon (S)
			current_move_targets_ = game_model_.GetAmazonTargets(current_start_pos_);
			break;
		}
		case kSelectingArrowTarget: {
			current_arrow_targets_ = game_model_.GetArrowTargets(current_end_pos_);
			break;
		}
		default:
			break;
	}
	
	// If kSelectingAmazon, the lists remain empty (cleared at the start of this function)
}

/**
 * @brief Checks if the current player has any legal moves remaining.
 * Transitions the state to kGameOver if no moves are found.
 */
void GameController::CheckForGameOver() {
	if (game_model_.IsGameOver()) {
		current_state_ = kGameOver;

		// The loser is the current_player_ (who just moved but has no moves left)
		int loser_id = game_model_.GetCurrentPlayer();

		std::cout << "Game Over! Player " << loser_id << " has no legal moves. Player " 
			  << (loser_id == kWhiteAmazon ? kBlackAmazon : kWhiteAmazon) << " wins.\n";
	}
}

// ----------------------------------------------------
// Rendering
// ----------------------------------------------------

/**
 * @brief Renders the UI based on the current program state (kMenu, kPlaying, kGameOver).
 */
void GameController::Render() {
	game_renderer_.BeginRender();

	switch (current_state_) {
		case kMenu: {
			game_renderer_.DrawMenu();
			break;
		}

		case kModeSelect: {
			game_renderer_.DrawModeSelectMenu();
			break;
		}

		case kPlaying: {
			const Coordinate* selected_amazon = nullptr;

			// Determine which cell is currently selected/highlighted for the user
			if (move_sub_state_ == kSelectingMoveTarget) {
				// Highlight the S position
				selected_amazon = &current_start_pos_;
			} else if (move_sub_state_ == kSelectingArrowTarget) {
				// Highlight the D position (where the amazon is temporarily)
				selected_amazon = &current_end_pos_;
			}

			// Pass the model, the currently selected coordinate, and the calculated highlights to the renderer
			game_renderer_.DrawGame(game_model_,
									selected_amazon,
									current_move_targets_,
									current_arrow_targets_);
			break;
		}

		case kPaused: {
			game_renderer_.DrawPaused();
			break;
		}

		case kGameOver: {
			game_renderer_.DrawGameOver(game_model_);
		}

		default:
			break;
	}

	game_renderer_.EndRender();
}