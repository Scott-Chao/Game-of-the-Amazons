#include "game_controller.h"
#include <iostream>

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
}

/**
 * @brief The main execution loop of the game. Handles continuous input, rendering, and exit conditions.
 */
void GameController::Run() {
	while (true) {
		HandleInput();
		Render();
		// Check for ESC key press to exit the game
		if (GetAsyncKeyState(VK_ESCAPE) & 0x8000) {
			break;
		}
	}
}

// ----------------------------------------------------
// Input Handling
// ----------------------------------------------------

/**
 * @brief Polls and processes all pending input messages (mouse clicks, key presses).
 */
void GameController::HandleInput() {
	ExMessage msg;

	// Consume all pending mouse / key messages
	while (peekmessage(&msg, EM_MOUSE | EM_KEY)) {
		if (msg.message == WM_LBUTTONDOWN) {
			// std::cout << "Mouse Click at (" << msg.x << ", " << msg.y << ")\n"; // Debug print

			switch (current_state_) {
				case kMenu:
					HandleMenuStateButtonClick(msg.x, msg.y);
					break;

				case kPlaying: {
					Coordinate coord;
					// Check if the click was on the board
					if (game_renderer_.PixelToLogical(msg.x, msg.y, &coord)) {
						// std::cout << "Clicked board cell: (" << coord.row << ", " << coord.col << ")\n"; // Debug print
						HandlePlayingStateClick(coord);
					}
					// Always check for button clicks in the playing state (e.g., Save button)
					HandlePlayingStateButtonClick(msg.x, msg.y);
					break;
				}

				case kGameOver:
					// No interaction allowed in kGameOver state currently
					break;
			}
		}
	}
}

/**
 * @brief Handles mouse clicks when the program is in the kMenu state.
 * @param x X-coordinate of the click.
 * @param y Y-coordinate of the click.
 */
void GameController::HandleMenuStateButtonClick(int x, int y) {
	// 0: New Game, 1: Load Game, 2: Exit Game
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
				UpdateHighlights(); // Clear highlights (UpdateHighlights returns early in kSelectingAmazon)
				std::cout << "Loaded saved game.\n";
			} else {
				std::cout << "Failed to load saved game.\n";
			}
			break;
		}

		case 2: { // Exit Game (Cannot exit directly, relies on ESC key in Run loop)
			std::cout << "Exit button pressed. Use ESC to terminate.\n";
			break;
		}

		default:
			break;
	}
}

/**
 * @brief Handles mouse clicks on non-board elements (buttons) in the kPlaying state (e.g., Save).
 * @param x X-coordinate of the click.
 * @param y Y-coordinate of the click.
 */
void GameController::HandlePlayingStateButtonClick(int x, int y) {
	// 0: Save Game (currently the only playing button)
	int button_index = game_renderer_.GetPlayingButtonIndex(x, y);

	if (button_index == 0) {
		game_model_.SaveGame("amazons_save.dat");
	}
}

/**
 * @brief Handles mouse clicks on the game board in the kPlaying state.
 * Implements the core 3-step move flow: select amazon -> select move target -> select arrow target.
 * @param coord The logical Coordinate of the clicked cell.
 */
void GameController::HandlePlayingStateClick(const Coordinate& coord) {
	const int (&board)[GameModel::kBoardSize][GameModel::kBoardSize] = game_model_.GetBoard();
	int cell_state = board[coord.row][coord.col];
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
				move_sub_state_ = kSelectingArrowTarget;
				UpdateHighlights(); // Calculate and show legal arrow targets (R)
				std::cout << "-> Selected Move Target D at (" << coord.row << ", " << coord.col << ")\n";
			} else if (coord == current_start_pos_) {
				// Clicking the start square S again cancels selection
				move_sub_state_ = kSelectingAmazon;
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
				if (game_model_.TryExecuteMove(final_move)) {
					std::cout << "-> Move executed successfully. Player switched.\n";

					CheckForGameOver();

					// Reset state for the next player's turn
					move_sub_state_ = kSelectingAmazon;
					UpdateHighlights(); // Clear highlights
				} else {
					// This should theoretically not happen if UpdateHighlights() is correct, 
					// but included for robustness.
					std::cout << "-> Internal error: Move execution failed.\n";
					move_sub_state_ = kSelectingAmazon;
					UpdateHighlights();
				}
			} else {
				// Invalid arrow selection: cancel the entire move and return to select a new amazon
				std::cout << "-> Invalid Arrow Target R at (" << coord.row << ", " << coord.col << "). Cancelling move.\n";
				move_sub_state_ = kSelectingAmazon;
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

	// Generate all legal moves to find the targets
	std::vector<Move> all_legal_moves = game_model_.GenerateLegalMoves();

	if (move_sub_state_ == kSelectingMoveTarget) {
		// Populate D targets: Find all unique EndPos where StartPos matches current_start_pos_
		for (const Move& move : all_legal_moves) {
			if (move.StartPos == current_start_pos_) {
				current_move_targets_.push_back(move.EndPos);
			}
		}
		// Note: Duplicates are handled implicitly by the renderer drawing highlights on the same spot.
	}
	else if (move_sub_state_ == kSelectingArrowTarget) {
		// Populate R targets: Find all unique ArrowPos where (S, D) matches (current_start_pos_, current_end_pos_)
		for (const Move& move : all_legal_moves) {
			if (move.StartPos == current_start_pos_ && move.EndPos == current_end_pos_) {
				current_arrow_targets_.push_back(move.ArrowPos);
			}
		}
	}
	
	// If kSelectingAmazon, the lists remain empty (cleared at the start of this function)
}

/**
 * @brief Checks if the current player has any legal moves remaining.
 * Transitions the state to kGameOver if no moves are found.
 */
void GameController::CheckForGameOver() {
	std::vector<Move> legal_moves = game_model_.GenerateLegalMoves();

	if (legal_moves.empty()) {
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

		case kGameOver: {
			// 1. Draw final board state
			game_renderer_.DrawGame(game_model_, nullptr, {}, {});

			// 2. Overlay a game-over message
			setfillcolor(RGB(100, 100, 100)); // Semi-transparent black background
			solidrectangle(0, 0, GameRenderer::kWindowWidth, GameRenderer::kWindowHeight);

			settextstyle(60, 0, _T("楷体"));
			settextcolor(WHITE);
			outtextxy(GameRenderer::kWindowWidth / 2 - 150, GameRenderer::kWindowHeight / 2 - 50, _T("游戏结束！"));

			int loser_id = game_model_.GetCurrentPlayer();
			const TCHAR* winner_name = (loser_id == kWhiteAmazon) ? _T("黑方") : _T("白方");

			TCHAR winner_text[100];
			_stprintf_s(winner_text, 100, _T("获胜者：%s"), winner_name);

			settextstyle(30, 0, _T("楷体"));
			outtextxy(GameRenderer::kWindowWidth / 2 - 150, GameRenderer::kWindowHeight / 2 + 50, winner_text);
			break;
		}

		default:
			break;
	}

	game_renderer_.EndRender();
}