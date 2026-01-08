#ifndef GAME_CONTROLLER_H_
#define GAME_CONTROLLER_H_

#include "game_model.h"
#include "game_renderer.h"
#include <graphics.h>
#include <vector>

/**
 * @brief Manages the game flow, user input, state transitions, and rendering.
 * It acts as the intermediary between the GameModel and GameRenderer.
 */
class GameController {
public:
	/**
	 * @brief Defines the main high-level states of the game.
	 */
	enum ProgramState {
		kMenu,
		kPlaying,
		kGameOver
	};

	/**
	 * @brief Defines the sub-states during the kPlaying phase for the 3-step move process.
	 */
	enum MoveSubState {
		kSelectingAmazon,
		kSelectingMoveTarget,
		kSelectingArrowTarget
	};

	/**
	 * @brief Constructor: Initializes the model, renderer, and sets the initial program state.
	 */
	GameController();

	/**
	 * @brief The main execution loop of the game. Handles continuous input, rendering, and exit conditions.
	 */
	void Run();

private:
	// --- Dependencies ---
	GameModel game_model_;
	GameRenderer game_renderer_;

	// --- State Variables ---
	ProgramState current_state_;
	MoveSubState move_sub_state_;

	// Coordinates storing the current move being composed (S -> D -> R)
	Coordinate current_start_pos_; // S: Start position of the Amazon
	Coordinate current_end_pos_;   // D: Destination position of the Amazon

	// Highlighting data calculated based on the current sub-state
	std::vector<Coordinate> current_move_targets_;  // Legal D positions
	std::vector<Coordinate> current_arrow_targets_; // Legal R positions

	// --- Input Handling ---
	/**
	 * @brief Polls and processes all pending input messages (mouse clicks, key presses).
	 */
	void HandleInput();
	
	/**
	 * @brief Handles mouse clicks when the program is in the kMenu state.
	 * @param x X-coordinate of the click.
	 * @param y Y-coordinate of the click.
	 */
	void HandleMenuStateButtonClick(int x, int y);

	/**
	 * @brief Handles mouse clicks on non-board elements (buttons) in the kPlaying state.
	 * @param x X-coordinate of the click.
	 * @param y Y-coordinate of the click.
	 */
	void HandlePlayingStateButtonClick(int x, int y);

	/**
	 * @brief Handles mouse clicks on the game board in the kPlaying state.
	 * Implements the core 3-step move logic.
	 * @param coord The logical Coordinate of the clicked cell.
	 */
	void HandlePlayingStateClick(const Coordinate& coord);

	// --- State Update & Logic ---
	/**
	 * @brief Calculates and populates the current_move_targets_ and current_arrow_targets_ vectors.
	 * This determines which squares are highlighted for the user.
	 */
	void UpdateHighlights();

	/**
	 * @brief Checks if the current player has any legal moves remaining.
	 * Transitions the state to kGameOver if no moves are found.
	 */
	void CheckForGameOver();

	// --- Rendering ---
	/**
	 * @brief Renders the UI based on the current program state (kMenu, kPlaying, kGameOver).
	 */
	void Render();
};

#endif