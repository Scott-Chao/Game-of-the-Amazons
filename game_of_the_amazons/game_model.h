#ifndef GAME_MODEL_H_
#define GAME_MODEL_H_

#include <vector>
#include <string>

/**
 * @brief Enum for the state of a cell on the game board.
 */
enum CellState {
	kEmpty = 0,
	kWhiteAmazon = 1,
	kBlackAmazon = 2,
	kArrow = 3
};

/**
 * @brief Represents a single coordinate (row, col) on the board.
 */
struct Coordinate {
	int row;
	int col;

	/**
	 * @brief Overloaded equality operator for easy coordinate comparison.
	 */
	bool operator==(const Coordinate& other) const {
		return row == other.row && col == other.col;
	}
};

/**
 * @brief Represents a full move in the game: Amazon move (Start->End) and Arrow shot (End->Arrow).
 */
struct Move {
	Coordinate StartPos;
	Coordinate EndPos;
	Coordinate ArrowPos;
};

class GameModel {
public:
	// Static configuration
	static constexpr int kBoardSize = 8;

	// Core game state
	int board_[kBoardSize][kBoardSize] = {};
	int current_player_ = kWhiteAmazon;

	/**
	 * @brief Initializes the board to the standard starting position.
	 */
	void InitializeBoard();

	/**
	 * @brief Returns a const reference to the game board array.
	 * @return const reference to board_[kBoardSize][kBoardSize].
	 */
	const int (&GetBoard() const)[kBoardSize][kBoardSize] { return board_; }
	
	/**
	 * @brief Gets the ID of the player whose turn it is.
	 * @return The current player ID (kWhiteAmazon or kBlackAmazon).
	 */
	int GetCurrentPlayer() const { return current_player_; }

	/**
	 * @brief Checks if a straight-line path between two coordinates is valid and unobstructed.
	 * @param start The starting coordinate.
	 * @param end The ending coordinate.
	 * @return true if the path is valid and end is empty, false otherwise.
	 */
	bool IsValidPath(const Coordinate& start, const Coordinate& end) const;

	/**
	 * @brief Attempts to execute a full Move-Shoot action.
	 * @param move The full Move (S->D->R) to execute.
	 * @return true if the move is legal and executed, false otherwise.
	 */
	bool TryExecuteMove(const Move& move);

	/**
	 * @brief Generates all legal moves for the current player.
	 * @return A vector of all possible Move structures.
	 */
	std::vector<Move> GenerateLegalMoves() const;

	/**
	 * @brief Saves the current game state to a file.
	 * @param filename The path to the save file.
	 * @return true on success, false on failure.
	 */
	bool SaveGame(const std::string& filename) const;

	/**
	 * @brief Loads the game state from a file.
	 * @param filename The path to the save file.
	 * @return true on success, false on failure.
	 */
	bool LoadGame(const std::string& filename);
};

#endif