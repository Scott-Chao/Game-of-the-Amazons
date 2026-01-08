#ifndef GAME_MODEL_H_
#define GAME_MODEL_H_

#include <vector>
#include <string>
#include <algorithm>
#include "bitboard.h"

// Cell state values stored in the 2D board and used to identify pieces.
enum CellState {
	kEmpty = 0,
	kWhiteAmazon = 1,
	kBlackAmazon = 2,
	kArrow = 3
};

// Simple (row, col) coordinate on the 8x8 board.
struct Coordinate {
	int row;
	int col;

	// Compare coordinates for equality.
	bool operator==(const Coordinate& other) const {
		return row == other.row && col == other.col;
	}
	bool operator!=(const Coordinate& other) const {
		return !(*this == other);
	}
};

// Represents a full Amazon move: move from StartPos to EndPos, then shoot ArrowPos.
struct Move {
	Coordinate StartPos;
	Coordinate EndPos;
	Coordinate ArrowPos;
};

class GameModel {
public:
	// Board dimensions.
	static constexpr int kBoardSize = 8;

	// Bitboard representation of pieces and arrows.
	Bitboard white_amazons_;
	Bitboard black_amazons_;
	Bitboard arrows_;
	Bitboard occupied_;
	BitboardState current_state_;

	// Current player index.
	CellState current_player_ = kWhiteAmazon;

	// Constructor: set empty initial state (bitboards and board array).
	GameModel();

	// Initialize the board to the standard starting position and reset turn.
	void InitializeBoard();

	// Return the cell state at the given (row, col).
	const CellState GetCellState(int row, int col) const {
		Bitboard mask = Bit(row, col);
		if (white_amazons_ & mask) {
			return kWhiteAmazon;
		} else if (black_amazons_ & mask) {
			return kBlackAmazon;
		} else if (arrows_ & mask) {
			return kArrow;
		} else {
			return kEmpty;
		}
	}

	// Return the full bitboard state.
	BitboardState GetBitboardState() const {
		return { white_amazons_, black_amazons_, arrows_, occupied_ };
	}

	// Return the cell state value for the player whose turn it is.
	CellState GetCurrentPlayer() const { return current_player_; }
	void SetCurrentPlayer(CellState player_id) { current_player_ = player_id; }

	// Validate a straight-line unobstructed path (horizontal, vertical, diagonal).
	bool IsValidPath(const Coordinate& start, const Coordinate& end) const;

	
	void MakeMove(const Move& move);
	void UndoLastMove();

	// Execute components of a move. These modify the board and bitboards.
	bool TryExecuteAmazonMove(const Coordinate& start_pos, const Coordinate& end_pos);
	bool TryExecuteArrowMove(const Coordinate& amazon_pos, const Coordinate& arrow_pos);
	void RevertLastAmazonMove();

	// Generate available movement/shot targets for a given amazon position.
	std::vector<Coordinate> GetAmazonTargets(const Coordinate& start_pos) const;
	std::vector<Coordinate> GetArrowTargets(const Coordinate& start_pos) const;

	Bitboard GetQueenMoves(int start_idx, Bitboard occupied_mask) const;

	// Enumerate all legal S->D->R moves for the current player.
	std::vector<Move> GenerateLegalMoves() const;
	int CountLegalMoves() const;

	void SwitchPlayer();

	// Game over when no legal moves remain for the current player.
	bool IsGameOver() const;

	CellState GetWinner() const;

	uint64_t GetHashKey() const { return hash_key_; }
	uint64_t ComputeFullHash() const;

	// Persistence: save/load current player and 2D board state to/from a file.
	bool SaveGame(const std::string& filename) const;
	bool LoadGame(const std::string& filename);

private:
	std::vector<Move> move_history_;

	uint64_t hash_key_;

	// Remember the last amazon move to allow undoing the amazon relocation.
	Coordinate last_amazon_start_pos_;
	Coordinate last_amazon_end_pos_;

	// Generate queen-like moves (8 directions) from start given an occupied mask.
	void GenerateQueenMoves(const Coordinate& start, 
							Bitboard occupied_mask, std::vector<Coordinate>& targets_out) const;

	// Search a single direction and append reachable coordinates until blocked.
	void SearchDirection(int row, int col, int d_row, int d_col, 
						 Bitboard occupied_mask, std::vector<Coordinate>& targets_out) const;
};

#endif