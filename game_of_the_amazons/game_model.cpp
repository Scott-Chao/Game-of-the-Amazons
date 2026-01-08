#include "game_model.h"
#include <iostream>
#include <fstream>
#include <cmath>
#include <vector>
#include <cstring>
#include <algorithm> // Needed for std::max/min if used, or for sorting if needed

// Directions for 8-way movement: N, S, W, E, NW, NE, SW, SE
const int kDirections[8][2] = {
	{-1, 0}, {1, 0}, {0, -1}, {0, 1},
	{-1, -1}, {-1, 1}, {1, -1}, {1, 1}
};

/**
 * @brief Returns the sign of an integer: 1 for positive, -1 for negative, 0 for zero.
 * @param val The integer value.
 * @return Sign of the value.
 */
static int Sign(int val) {
	if (val > 0) return 1;
	if (val < 0) return -1;
	return 0;
}

// ----------------------------------------------------
// Core Initialization
// ----------------------------------------------------

/**
 * @brief Initializes the board to the standard starting position and sets the current player.
 */
void GameModel::InitializeBoard() {
	// 1. Clear the entire board
	for (int i = 0; i < kBoardSize; ++i) {
		for (int j = 0; j < kBoardSize; ++j) {
			board_[i][j] = kEmpty;
		}
	}

	// 2. Place white amazons (ID 1)
	// Using the standard 8x8 layout for Amazons based on typical setups (Adjusted for 8x8)
	board_[5][0] = kWhiteAmazon;
	board_[7][2] = kWhiteAmazon;
	board_[7][5] = kWhiteAmazon;
	board_[5][7] = kWhiteAmazon;

	// 3. Place black amazons (ID 2)
	board_[0][2] = kBlackAmazon;
	board_[2][0] = kBlackAmazon;
	board_[2][7] = kBlackAmazon;
	board_[0][5] = kBlackAmazon;

	// 4. White moves first
	current_player_ = kWhiteAmazon;
}


// ----------------------------------------------------
// Rule Enforcement
// ----------------------------------------------------

/**
 * @brief Check whether a straight-line path from start to end is valid (horizontal, vertical, or diagonal)
 * and unobstructed. The end cell must be empty.
 * * @param start The starting coordinate.
 * @param end The ending coordinate.
 * @return true if the path is valid and end is empty, false otherwise.
 */
bool GameModel::IsValidPath(const Coordinate& start, const Coordinate& end) const {
	// 1. Check basic constraints
	if (start == end) {
		return false; // Cannot move to the same square
	}
	if (end.row < 0 || end.row >= kBoardSize || end.col < 0 || end.col >= kBoardSize) {
		return false; // End position is out of bounds
	}

	// 2. Check linearity (horizontal, vertical, or diagonal)
	int d_row = end.row - start.row;
	int d_col = end.col - start.col;

	bool is_linear = (d_row == 0) || (d_col == 0) || (std::abs(d_row) == std::abs(d_col));

	if (!is_linear) {
		return false; // Not a straight line move
	}

	// 3. Check destination cell state
	if (board_[end.row][end.col] != kEmpty) {
		return false; // Destination must be empty (for both move and arrow shot)
	}

	// 4. Walk along the path and check for obstruction
	int dr = Sign(d_row);
	int dc = Sign(d_col);

	int current_row = start.row + dr;
	int current_col = start.col + dc;

	// Walk along the path (excluding the end cell, as its emptiness is already checked)
	while (current_row != end.row || current_col != end.col) {
		if (board_[current_row][current_col] != kEmpty) {
			return false; // Path is blocked by a piece or arrow
		}

		current_row += dr;
		current_col += dc;
	}

	return true;
}

// ----------------------------------------------------
// Move Execution
// ----------------------------------------------------

/**
 * @brief Attempt to execute a full move (Amazon move S->D and Arrow shot D->R).
 * * @param move The full Move (StartPos, EndPos, ArrowPos) to execute.
 * @return true if the move is legal and applied to the board, false otherwise.
 */
bool GameModel::TryExecuteMove(const Move& move) {
	// 1. Basic validation
	if (move.StartPos == move.EndPos || move.EndPos == move.ArrowPos) {
		return false;
	}

	int start_cell_state = board_[move.StartPos.row][move.StartPos.col];

	// 2. Check ownership
	if (start_cell_state != current_player_) {
		return false; // Cannot move opponent's piece
	}

	// 3. Validate Amazon's move path (S -> D)
	if (!IsValidPath(move.StartPos, move.EndPos)) {
		return false; 
	}

	// 4. Validate Arrow's shot path (D -> R)
	
	// Temporarily simulate the Amazon move to check the arrow path legality
	// The path S->D has been confirmed, so we can temporarily modify the board.
	
	// Remove amazon from S
	board_[move.StartPos.row][move.StartPos.col] = kEmpty;
	// Place amazon at D
	board_[move.EndPos.row][move.EndPos.col] = start_cell_state;

	// Check whether the arrow path from the new amazon position (D) to R is valid
	bool is_arrow_path_valid = IsValidPath(move.EndPos, move.ArrowPos);

	if (!is_arrow_path_valid) {
		// Arrow invalid: Roll back the entire tentative move
		board_[move.EndPos.row][move.EndPos.col] = kEmpty;
		board_[move.StartPos.row][move.StartPos.col] = start_cell_state;
		return false;
	}

	// 5. Finalize the move (board is already in the S->D state)
	
	// Fire the arrow (D -> R)
	board_[move.ArrowPos.row][move.ArrowPos.col] = kArrow;

	// 6. Switch player
	current_player_ = (current_player_ == kWhiteAmazon) ? kBlackAmazon : kWhiteAmazon;

	return true;
}


// ----------------------------------------------------
// Legal Move Generation
// ----------------------------------------------------

/**
 * @brief Generates all legal Move-Shoot (S->D->R) combinations for the current player.
 * @return A vector of all possible legal Move structures.
 */
std::vector<Move> GameModel::GenerateLegalMoves() const {
	std::vector<Move> legal_moves;

	// Iterate over the entire board to find the current player's amazons (S)
	for (int sr = 0; sr < kBoardSize; ++sr) {
		for (int sc = 0; sc < kBoardSize; ++sc) {

			if (board_[sr][sc] != current_player_) {
				continue;
			}

			Coordinate start_pos = {sr, sc};

			// --- S -> D (Amazon Move) Search ---
			for (int i = 0; i < 8; ++i) { // 8 directions for move
				int dr = kDirections[i][0];
				int dc = kDirections[i][1];

				for (int step = 1; step < kBoardSize; ++step) {
					int er = sr + dr * step; // EndPos Row
					int ec = sc + dc * step; // EndPos Col

					// 1. Boundary and Path Check for S->D
					if (er < 0 || er >= kBoardSize || ec < 0 || ec >= kBoardSize) {
						break; // Out of bounds
					}
					if (board_[er][ec] != kEmpty) {
						break; // Blocked by a piece or arrow
					}

					Coordinate end_pos = {er, ec};

					// 2. Prepare simulated board for D -> R check
					// We only need a temporary copy to check the arrow shot from EndPos (D)
					int check_board[kBoardSize][kBoardSize];
					std::memcpy(check_board, board_, sizeof(check_board));

					// Simulate Amazon move: S becomes Empty
					check_board[sr][sc] = kEmpty;
					// D remains Empty in the check_board because the Amazon at D does not block its own arrow
					// The new amazon position (D) is the origin of the arrow path.

					// --- D -> R (Arrow Shot) Search ---
					for (int j = 0; j < 8; ++j) { // 8 directions for arrow shot
						int dr_r = kDirections[j][0];
						int dc_c_r = kDirections[j][1];

						for (int step_r = 1; step_r < kBoardSize; ++step_r) {
							int ar = er + dr_r * step_r; // ArrowPos Row
							int ac = ec + dc_c_r * step_r; // ArrowPos Col

							// 3. Boundary Check for D->R
							if (ar < 0 || ar >= kBoardSize || ac < 0 || ac >= kBoardSize) {
								break; // Out of bounds
							}

							// 4. Path/Destination Obstruction Check in simulated board
							if (check_board[ar][ac] != kEmpty) {
								break; // Blocked by an arrow or another amazon (not the one at D)
							}

							// Valid arrow position found, add the full move
							Coordinate arrow_pos = {ar, ac};

							legal_moves.push_back({start_pos, end_pos, arrow_pos});
						}
					}
				}
			}
		}
	}

	return legal_moves;
}

// ----------------------------------------------------
// Persistence (Save/Load)
// ----------------------------------------------------

/**
 * @brief Saves the current game state (player turn and board) to a file.
 * * @param filename The path to the save file (e.g., "amazons_save.dat").
 * @return true on success, false on failure.
 */
bool GameModel::SaveGame(const std::string& filename) const {
	// Open file stream for writing
	std::ofstream outfile(filename);

	if (!outfile.is_open()) {
		std::cerr << "Error: Could not open file for saving: " << filename << std::endl;
		return false;
	}

	// Write current player ID
	outfile << current_player_ << "\n";

	// Write board state (10x10 grid)
	for (int i = 0; i < kBoardSize; ++i) {
		for (int j = 0; j < kBoardSize; ++j) {
			// Write cell state, separating with a space, but not after the last column
			outfile << board_[i][j] << (j == kBoardSize - 1 ? "" : " ");
		}
		outfile << "\n"; // New line after each row
	}

	outfile.close();
	std::cout << "Game saved successfully to: " << filename << std::endl;
	return true;
}

/**
 * @brief Loads the game state (player turn and board) from a file.
 * * @param filename The path to the save file (e.g., "amazons_save.dat").
 * @return true on success, false on failure.
 */
bool GameModel::LoadGame(const std::string& filename) {
	// Open file stream for reading
	std::ifstream infile(filename);

	if (!infile.is_open()) {
		std::cerr << "Error: Could not open file for loading: " << filename << std::endl;
		return false;
	}

	// Read current player ID
	if (!(infile >> current_player_)) {
		std::cerr << "Error: Failed to read current player from file: " << filename << std::endl;
		return false;
	}
    
    // Basic validation of player ID
    if (current_player_ != kWhiteAmazon && current_player_ != kBlackAmazon) {
        std::cerr << "Error: Invalid player ID read from file: " << current_player_ << std::endl;
        return false;
    }

	// Read board state (8 * 8 grid)
	for (int i = 0; i < kBoardSize; ++i) {
		for (int j = 0; j < kBoardSize; ++j) {
			if (!(infile >> board_[i][j])) {
				std::cerr << "Error: Failed to read board state at (" << i << ", " << j << ") from file: " << filename << std::endl;
				return false;
			}
		}
	}

	infile.close();
	std::cout << "Game loaded successfully from: " << filename << std::endl;
	return true;
}
