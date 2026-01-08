#include "game_model.h"
#include "ai_engine.h"
#include "game_constant.h"
#include <chrono>
#include <iostream>
#include <fstream>
#include <cmath>
#include <vector>
#include <cstring>
#include <algorithm> 

// Return sign of integer: -1, 0, or 1.
static int Sign(int val) {
	if (val > 0) return 1;
	if (val < 0) return -1;
	return 0;
}


// Initial bitboard positions for both sides.
static constexpr Bitboard kInitialWhiteAmazons = 
	Bit(7, 2) | Bit(7, 5) | Bit(5, 0) | Bit(5, 7);
static constexpr Bitboard kInitialBlackAmazons = 
	Bit(0, 2) | Bit(0, 5) | Bit(2, 0) | Bit(2, 7);

static Coordinate kIndexToCoord[GameModel::kBoardSize * GameModel::kBoardSize] = {};
Bitboard kRayMasks[GameModel::kBoardSize * GameModel::kBoardSize][8] = {};

void InitIndexToCoord() {
	for (int i = 0; i < GameModel::kBoardSize * GameModel::kBoardSize; i++) {
		BitIndexToCoord(i, &kIndexToCoord[i].row, &kIndexToCoord[i].col);
	}
}

void PrecomputeRayMasks() {
	for (int start_idx = 0; start_idx < GameModel::kBoardSize * GameModel::kBoardSize; ++start_idx) {
		int r_start = kIndexToCoord[start_idx].row;
		int c_start = kIndexToCoord[start_idx].col;

		for (int dir = 0; dir < 8; ++dir) {
			Bitboard mask = 0ULL;
			int r = r_start;
			int c = c_start;

			while (true) {
				r += kDirections[dir][0];
				c += kDirections[dir][1];

				if (r < 0 || r >= GameModel::kBoardSize || c < 0 || c >= GameModel::kBoardSize) {
					break; 
				}

				mask |= Bit(r, c);
			}
			kRayMasks[start_idx][dir] = mask;
		}
	}
}

// -------------------------------
// Construction / Initialization
// -------------------------------

// Construct an empty GameModel: clear 2D board and bitboards.
GameModel::GameModel()
	: current_player_(kWhiteAmazon),
	white_amazons_(0ULL),
	black_amazons_(0ULL),
	arrows_(0ULL),
	occupied_(0ULL),
	current_state_({white_amazons_, black_amazons_, arrows_, occupied_}),
	last_amazon_start_pos_{ -1, -1 },
	last_amazon_end_pos_{ -1, -1 } {
}

// Set bitboards to the standard starting layout and sync 2D view.
void GameModel::InitializeBoard() {
	white_amazons_ = kInitialWhiteAmazons;
	black_amazons_ = kInitialBlackAmazons;
	arrows_ = 0ULL;
	occupied_ = white_amazons_ | black_amazons_ | arrows_;
	current_player_ = kWhiteAmazon;
	PrecomputeRayMasks();
	InitIndexToCoord();
}

// -------------------------------
// Move generation utilities
// -------------------------------

// Walk in a single direction from (row,col) and collect reachable squares until blocked.
void GameModel::SearchDirection(int row, int col, int d_row, int d_col,
	Bitboard occupied_mask, std::vector<Coordinate>& targets_out) const {
	int r = row + d_row;
	int c = col + d_col;

	while (r >= 0 && r < kBoardSize && c >= 0 && c < kBoardSize) {
		Bitboard target_bit = Bit(r, c);

		if (occupied_mask & target_bit) {
			break;
		}

		targets_out.push_back({ r, c });

		r += d_row;
		c += d_col;
	}
}

Bitboard GameModel::GetQueenMoves(int start_idx, Bitboard occupied_mask) const {
	Bitboard legal_targets = 0ULL;

	for (int dir = 0; dir < 8; ++dir) {
		Bitboard ray_mask = kRayMasks[start_idx][dir];
		Bitboard blockers = occupied_mask & ray_mask;

		if (blockers == 0ULL) {
			legal_targets |= ray_mask;
			continue;
		}

		int delta = kDirections[dir][0] * 8 + kDirections[dir][1];

		Bitboard valid_ray_segment = 0ULL;

		if (delta > 0) {
			unsigned long lsb_index;
			_BitScanForward64(&lsb_index, blockers);
			Bitboard first_blocker = (1ULL << lsb_index);
			valid_ray_segment = ray_mask & (first_blocker - 1);
		} else {
			unsigned long msb_index;
			_BitScanReverse64(&msb_index, blockers);
			Bitboard first_blocker = (1ULL << msb_index);
			valid_ray_segment = ray_mask & (~(first_blocker | (first_blocker - 1)));
		}

		legal_targets |= valid_ray_segment;
	}

	return legal_targets;
}

// Generate queen-like moves (8 directions) from start, given an occupied mask.
void GameModel::GenerateQueenMoves(const Coordinate& start, Bitboard occupied_mask, std::vector<Coordinate>& targets_out) const {
	targets_out.clear();
	for (int i = 0; i < 8; ++i) {
		SearchDirection(start.row, start.col, kDirections[i][0], kDirections[i][1], occupied_mask, targets_out);
	}
}

// Return all squares an amazon can move to from start_pos (using full occupied mask).
std::vector<Coordinate> GameModel::GetAmazonTargets(const Coordinate& start_pos) const {
	std::vector<Coordinate> targets;
	GenerateQueenMoves(start_pos, occupied_, targets);
	return targets;
}

// Return all squares an amazon could shoot an arrow to from start_pos (using full occupied mask).
std::vector<Coordinate> GameModel::GetArrowTargets(const Coordinate& start_pos) const {
	std::vector<Coordinate> targets;
	GenerateQueenMoves(start_pos, occupied_, targets);
	return targets;
}

// -------------------------------
// Path validation / rules
// -------------------------------

// Check straight-line path (horiz/vert/diag) is valid and unobstructed. Destination must be empty.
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
	if (Bit(end.row, end.col) & occupied_) {
		return false; // Destination must be empty (for both move and arrow shot)
	}

	// 4. Walk along the path and check for obstruction
	int dr = Sign(d_row);
	int dc = Sign(d_col);

	int current_row = start.row + dr;
	int current_col = start.col + dc;

	// Walk along the path (excluding the end cell, as its emptiness is already checked)
	while (current_row != end.row || current_col != end.col) {
		if (Bit(current_row, current_col) & occupied_) {
			return false; // Path is blocked by a piece or arrow
		}

		current_row += dr;
		current_col += dc;
	}

	return true;
}

// -------------------------------
// Move execution and undo
// -------------------------------

// Attempt to execute the amazon relocation portion of a move.
bool GameModel::TryExecuteAmazonMove(const Coordinate& start_pos, const Coordinate& end_pos) {
	if (current_player_ == kEmpty) {
		return false;
	} else if (current_player_ == kWhiteAmazon &&
		!(Bit(start_pos.row, start_pos.col) & white_amazons_)) {
		return false;
	} else if (current_player_ == kBlackAmazon &&
		!(Bit(start_pos.row, start_pos.col) & black_amazons_)) {
		return false;
	}

	if (!IsValidPath(start_pos, end_pos)) {
		return false;
	}

	last_amazon_start_pos_ = start_pos;
	last_amazon_end_pos_ = end_pos;

	Bitboard start_mask = Bit(start_pos.row, start_pos.col);
	Bitboard end_mask = Bit(end_pos.row, end_pos.col);

	if (current_player_ == kWhiteAmazon) {
		white_amazons_ = (white_amazons_ & (~start_mask)) | end_mask;
	} else {
		black_amazons_ = (black_amazons_ & (~start_mask)) | end_mask;
	}

	occupied_ = white_amazons_ | black_amazons_ | arrows_;

	current_state_ = { white_amazons_, black_amazons_, arrows_, occupied_ };

	return true;
}

// Attempt to execute the arrow shot portion and finalize the turn.
bool GameModel::TryExecuteArrowMove(const Coordinate& amazon_pos, const Coordinate& arrow_pos) {
	if (current_player_ == kEmpty || !IsValidPath(amazon_pos, arrow_pos)) {
		return false;
	}

	Bitboard arrow_mask = Bit(arrow_pos.row, arrow_pos.col);
	arrows_ |= arrow_mask;

	occupied_ = white_amazons_ | black_amazons_ | arrows_;

	current_state_ = { white_amazons_, black_amazons_, arrows_, occupied_ };

	SwitchPlayer();

	last_amazon_start_pos_ = { -1, -1 };
	last_amazon_end_pos_ = { -1, -1 };

	return true;
}

void GameModel::MakeMove(const Move& move) {
	move_history_.push_back(move);

	int start_idx = CoordToBitIndex(move.StartPos.row, move.EndPos.col);
	int end_idx = CoordToBitIndex(move.EndPos.row, move.EndPos.col);
	int arrow_idx = CoordToBitIndex(move.ArrowPos.row, move.EndPos.col);

	Bitboard start_bit = Bit(move.StartPos.row, move.StartPos.col);
	Bitboard end_bit = Bit(move.EndPos.row, move.EndPos.col);
	Bitboard arrow_bit = Bit(move.ArrowPos.row, move.ArrowPos.col);

	int player_layer = (current_player_ == kWhiteAmazon) ? 0 : 1;
    hash_key_ ^= Zobrist::table[player_layer][start_idx];

	hash_key_ ^= Zobrist::table[player_layer][end_idx];

	hash_key_ ^= Zobrist::table[2][arrow_idx];

	hash_key_ ^= Zobrist::black_turn;

	if (current_player_ == kWhiteAmazon) {
		white_amazons_ = (white_amazons_ & (~start_bit)) | end_bit;
	}
	else {
		black_amazons_ = (black_amazons_ & (~start_bit)) | end_bit;
	}

	arrows_ |= arrow_bit;
	occupied_ = white_amazons_ | black_amazons_ | arrows_;

	current_state_ = { white_amazons_, black_amazons_, arrows_, occupied_ };

	SwitchPlayer();
}

// Undo the last amazon relocation if an arrow placement failed.
void GameModel::UndoLastMove() {
	if (move_history_.empty()) {
		return;
	}

	const Move last_move = move_history_.back();
	move_history_.pop_back();

	SwitchPlayer();

	Bitboard arrow_bit = Bit(last_move.ArrowPos.row, last_move.ArrowPos.col);
	arrows_ &= ~arrow_bit;

	Bitboard start_bit = Bit(last_move.StartPos.row, last_move.StartPos.col);
	Bitboard end_bit = Bit(last_move.EndPos.row, last_move.EndPos.col);

	if (current_player_ == kWhiteAmazon) {
		white_amazons_ = (white_amazons_ & (~end_bit)) | start_bit;
	} else {
		black_amazons_ = (black_amazons_ & (~end_bit)) | start_bit;
	}

	occupied_ = white_amazons_ | black_amazons_ | arrows_;

	current_state_ = { white_amazons_, black_amazons_, arrows_, occupied_ };
}


// -------------------------------
// Legal move enumeration
// -------------------------------

// Generate all legal S->D->R moves for the current player.
std::vector<Move> GameModel::GenerateLegalMoves() const {
	std::vector<Move> legal_moves;
	legal_moves.reserve(40000);
	Bitboard player_amazons = (current_player_ == kWhiteAmazon) ? white_amazons_ : black_amazons_;
	Bitboard current_amazons = player_amazons;

	while (current_amazons != 0) {
		int start_idx = PopLSB(current_amazons);

		Bitboard start_bit = (1ULL << start_idx);
		Coordinate start_coord = kIndexToCoord[start_idx];

		Bitboard move_targets_board = GetQueenMoves(start_idx, occupied_);
		Bitboard current_move_targets = move_targets_board;

		while (current_move_targets != 0) {
			int end_idx = PopLSB(current_move_targets);

			Bitboard end_bit = (1ULL << end_idx);
			Coordinate end_coord = kIndexToCoord[end_idx];

			Bitboard arrow_occupied_mask = (occupied_ & (~start_bit)) | end_bit;

			Bitboard arrow_targets_board = GetQueenMoves(end_idx, arrow_occupied_mask);
			Bitboard current_arrow_targets = arrow_targets_board;

			while (current_arrow_targets != 0) {
				int arrow_idx = PopLSB(current_arrow_targets);

				Coordinate arrow_coord = kIndexToCoord[arrow_idx];

				legal_moves.push_back({ start_coord, end_coord, arrow_coord });
			}
		}
	}

	return legal_moves;
}

int GameModel::CountLegalMoves() const {
	int move_count = 0;
		
	Bitboard player_amazons = (current_player_ == kWhiteAmazon) ? white_amazons_ : black_amazons_;
	Bitboard current_amazons = player_amazons;
	
	while (current_amazons != 0) {
		int start_idx = PopLSB(current_amazons); 
		Bitboard start_bit = (1ULL << start_idx);

		Bitboard move_targets_board = GetQueenMoves(start_idx, occupied_);
		Bitboard current_move_targets = move_targets_board;

		while (current_move_targets != 0) {
			int end_idx = PopLSB(current_move_targets);
			
			Bitboard arrow_occupied_mask = (occupied_ & (~start_bit)) | (1ULL << end_idx);

			Bitboard arrow_targets_board = GetQueenMoves(end_idx, arrow_occupied_mask);
			Bitboard current_arrow_targets = arrow_targets_board;

			while (current_arrow_targets != 0) {
				PopLSB(current_arrow_targets);
				move_count++;
			}
		}
	}

	return move_count;
}

void GameModel::SwitchPlayer() {
	current_player_ = (current_player_ == kWhiteAmazon) ? kBlackAmazon : kWhiteAmazon;
}

bool GameModel::IsGameOver() const {
	std::vector<Move> legal_moves;
	legal_moves = GenerateLegalMoves();
	return legal_moves.empty();
}

CellState GameModel::GetWinner() const {
	if (!IsGameOver()) {
		return kEmpty;
	}

	return (current_player_ == kWhiteAmazon) ? kBlackAmazon : kWhiteAmazon;
}

uint64_t ComputeFullHash(const GameModel& model) {
	uint64_t h = 0;
	Bitboard white = model.GetBitboardState().white_amazons;
	Bitboard black = model.GetBitboardState().black_amazons;
	Bitboard arrows = model.GetBitboardState().arrows;

	while (white) {
		int idx = FindLSBIndex(white);
		h ^= Zobrist::table[0][idx];
		white &= (white - 1);
	}
	while (black) {
		int idx = FindLSBIndex(black);
		h ^= Zobrist::table[1][idx];
		black &= (black - 1);
	}
	while (arrows) {
		int idx = FindLSBIndex(arrows);
		h ^= Zobrist::table[2][idx];
		arrows &= (arrows - 1);
	}

	if (model.GetCurrentPlayer() == kBlackAmazon) {
		h ^= Zobrist::black_turn;
	}

	return h;
}

// -------------------------------
// Persistence: Save / Load
// -------------------------------

// Save current player and Bitboard to a text file.
bool GameModel::SaveGame(const std::string& filename) const {
	// Open file stream for writing
	std::ofstream outfile(filename);

	if (!outfile.is_open()) {
		std::cerr << "Error: Could not open file for saving: " << filename << std::endl;
		return false;
	}

	// Write current player ID
	outfile << current_player_ << "\n";

	// Write Bitboard state (8 * 8 grid)
	outfile << white_amazons_ << "\n";
	outfile << black_amazons_ << "\n";
	outfile << arrows_ << "\n";

	outfile.close();
	std::cout << "Game saved successfully to: " << filename << std::endl;
	return true;
}

// Load current player and board state from a file and sync bitboards.
bool GameModel::LoadGame(const std::string& filename) {
	// Open file stream for reading
	std::ifstream infile(filename);

	if (!infile.is_open()) {
		std::cerr << "Error: Could not open file for loading: " << filename << std::endl;
		return false;
	}

	// Read current player ID
	int current_player_id;
	if (!(infile >> current_player_id)) {
		std::cerr << "Error: Failed to read current player from file: " << filename << std::endl;
		return false;
	}
	current_player_ = static_cast<CellState>(current_player_id);
	
	// Basic validation of player ID
	if (current_player_ != kWhiteAmazon && current_player_ != kBlackAmazon) {
		std::cerr << "Error: Invalid player ID read from file: " << current_player_ << std::endl;
		return false;
	}

	// Read Bitboard state (8 * 8 grid)
	infile >> white_amazons_ >> black_amazons_ >> arrows_;
	occupied_ = white_amazons_ | black_amazons_ | arrows_;

	infile.close();
	std::cout << "Game loaded successfully from: " << filename << std::endl;
	return true;
}
