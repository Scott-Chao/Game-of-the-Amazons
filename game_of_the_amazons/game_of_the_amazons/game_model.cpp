#include "game_model.h"

#include <algorithm>
#include <chrono>
#include <cmath>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <vector>
#include <sstream> // Added for string stream operations

#include <cerrno>

#include "ai_engine.h"
#include "game_constant.h"

namespace fs = std::filesystem;

// -----------------------------------------------------------------------------
// Internal Helpers & Constants (Anonymous Namespace)
// -----------------------------------------------------------------------------

namespace {

// Helper to return the sign of an integer (-1, 0, 1).
int Sign(int val) {
    if (val > 0) return 1;
    if (val < 0) return -1;
    return 0;
}

// Initial positions for standard Amazon Chess (8x8).
constexpr Bitboard kInitialWhiteAmazons =
    Bit(7, 2) | Bit(7, 5) | Bit(5, 0) | Bit(5, 7);
constexpr Bitboard kInitialBlackAmazons =
    Bit(0, 2) | Bit(0, 5) | Bit(2, 0) | Bit(2, 7);

// Converts a coordinate to an algebraic string (e.g., A1).
std::string CoordToString(const Coordinate& coord) {
    if (coord.row < 0 || coord.row >= GameModel::kBoardSize ||
        coord.col < 0 || coord.col >= GameModel::kBoardSize) {
        return "XX";
    }
    char col_char = 'A' + coord.col;
    char row_char = '1' + (GameModel::kBoardSize - 1 - coord.row);

    return std::string() + col_char + row_char;
}

// Converts an algebraic string (e.g., A1) to a coordinate.
uint8_t StringToCoord(const std::string& alg) {
    int row = -1, col = -1;
    if (alg.length() != 2) return -1;

    char col_char = alg[0];
    char row_char = alg[1];

    if (col_char >= 'A' && col_char < 'A' + GameModel::kBoardSize) {
        col = col_char - 'A';
    }

    if (row_char >= '1' && row_char <= '8') {
        row = GameModel::kBoardSize - (row_char - '0');
    }

    return CoordToBitIndex(row, col);
}

}  // namespace

// -----------------------------------------------------------------------------
// Global Data Definitions (from bitboard.h)
// -----------------------------------------------------------------------------

Coordinate kIndexToCoord[GameModel::kBoardArea] = {};

// Initialize the lookup table for bit index to coordinate conversion.
void InitIndexToCoord() {
    for (int i = 0; i < GameModel::kBoardArea; i++) {
        BitIndexToCoord(i, &kIndexToCoord[i].row, &kIndexToCoord[i].col);
    }
}

Bitboard kRayMasks[GameModel::kBoardArea][8] = {};
Bitboard kNeighborMasks[GameModel::kBoardArea] = {};

// Inits ray masks for all squares and directions.
void InitRayMasks() {
    for (int start_idx = 0; start_idx < GameModel::kBoardArea; ++start_idx) {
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

// Inits neighbor masks for all squares.
void InitNeighborMasks() {
    for (int idx = 0; idx < 64; ++idx) {
        int row = idx / 8;
        int col = idx % 8;

        Bitboard mask = 0ULL;
        for (int dir = 0; dir < 8; ++dir) {
            int nr = row + kDirections[dir][0];
            int nc = col + kDirections[dir][1];
            if (nr >= 0 && nr < 8 && nc >= 0 && nc < 8) {
                int neighbor_idx = nr * 8 + nc;
                mask |= (1ULL << neighbor_idx);
            }
        }
        kNeighborMasks[idx] = mask;
    }
}

// -----------------------------------------------------------------------------
// GameModel Implementation
// -----------------------------------------------------------------------------

GameModel::GameModel()
    : current_player_(kBlackAmazon),
      white_amazons_(0ULL),
      black_amazons_(0ULL),
      arrows_(0ULL),
      occupied_(0ULL),
      current_state_({white_amazons_, black_amazons_, arrows_, occupied_}),
      hash_key_(0),
      last_amazon_start_pos_{-1, -1},
      last_amazon_end_pos_{-1, -1} {
}

void GameModel::InitializeBoard() {
    static bool initialized = false;
    if (!initialized) {
        InitIndexToCoord();
        InitRayMasks();
        InitNeighborMasks();
        Zobrist::InitZobrist();
        initialized = true;
    }

    white_amazons_ = kInitialWhiteAmazons;
    black_amazons_ = kInitialBlackAmazons;
    arrows_ = 0ULL;
    occupied_ = white_amazons_ | black_amazons_ | arrows_;
    current_player_ = kBlackAmazon;
    current_state_ = {white_amazons_, black_amazons_, arrows_, occupied_};

    hash_key_ = ComputeFullHash();
    move_history_.clear();
    game_record_.clear();
}

const CellState GameModel::GetCellState(int row, int col) const {
    Bitboard mask = Bit(row, col);
    if (white_amazons_ & mask) return kWhiteAmazon;
    if (black_amazons_ & mask) return kBlackAmazon;
    if (arrows_ & mask) return kArrow;
    return kEmpty;
}

// -----------------------------------------------------------------------------
// Movement Logic
// -----------------------------------------------------------------------------

Bitboard GameModel::GetQueenMoves(int start_idx, Bitboard occupied_mask) const {
    Bitboard legal_targets = 0ULL;

    for (int dir = 0; dir < 8; ++dir) {
        Bitboard ray_mask = kRayMasks[start_idx][dir];
        Bitboard blockers = occupied_mask & ray_mask;

        if (blockers == 0ULL) {
            legal_targets |= ray_mask;
            continue;
        }

        // Calculate relative direction delta to determine LSB vs MSB search.
        int delta = kDirections[dir][0] * 8 + kDirections[dir][1];
        Bitboard valid_ray_segment = 0ULL;

        if (delta > 0) {
            // Forward direction: blocker is the LSB.
            int lsb_index = FindLSBIndex(blockers);
            Bitboard first_blocker = (1ULL << lsb_index);
            valid_ray_segment = ray_mask & (first_blocker - 1);
        } else {
            // Backward direction: blocker is the MSB.
            int msb_index = FindMSBIndex(blockers);
            Bitboard first_blocker = (1ULL << msb_index);
            valid_ray_segment = ray_mask & (~(first_blocker | (first_blocker - 1)));
        }

        legal_targets |= valid_ray_segment;
    }

    return legal_targets;
}

int GameModel::GenerateLegalMoves(Move* moves_buffer) const {
    int count = 0;
    
    Bitboard player_amazons = (current_player_ == kWhiteAmazon) ? white_amazons_ : black_amazons_;
    Bitboard current_amazons = player_amazons;

    while (current_amazons != 0) {
        int start_idx = PopLSB(current_amazons);
        Bitboard start_bit = (1ULL << start_idx);

        Bitboard move_targets_board = GetQueenMoves(start_idx, occupied_);
        
        while (move_targets_board != 0) {
            int end_idx = PopLSB(move_targets_board);
            Bitboard end_bit = (1ULL << end_idx);

            Bitboard arrow_occupied_mask = (occupied_ ^ start_bit) | end_bit;
            Bitboard arrow_targets_board = GetQueenMoves(end_idx, arrow_occupied_mask);

            while (arrow_targets_board != 0) {
                int arrow_idx = PopLSB(arrow_targets_board);
                moves_buffer[count++] = Move(start_idx, end_idx, arrow_idx);
            }
        }
    }
    return count;
}

// -----------------------------------------------------------------------------
// Game Rule Validation & Execution
// -----------------------------------------------------------------------------

bool GameModel::IsValidPath(const Coordinate& start, const Coordinate& end) const {
    if (start == end) return false;
    if (end.row < 0 || end.row >= kBoardSize || end.col < 0 || end.col >= kBoardSize) return false;

    int d_row = end.row - start.row;
    int d_col = end.col - start.col;

    // Check diagonal or straight lines
    if (!((d_row == 0) || (d_col == 0) || (std::abs(d_row) == std::abs(d_col)))) {
        return false;
    }

    // Destination must be empty
    if (Bit(end.row, end.col) & occupied_) return false;

    int dr = Sign(d_row);
    int dc = Sign(d_col);
    int current_row = start.row + dr;
    int current_col = start.col + dc;

    // Walk path to ensure no obstructions
    while (current_row != end.row || current_col != end.col) {
        if (Bit(current_row, current_col) & occupied_) return false;
        current_row += dr;
        current_col += dc;
    }
    return true;
}

bool GameModel::TryExecuteAmazonMove(const Coordinate& start, const Coordinate& end) {
    if (current_player_ == kEmpty) return false;

    Bitboard my_amazons = (current_player_ == kWhiteAmazon) ? white_amazons_ : black_amazons_;
    if (!(Bit(start.row, start.col) & my_amazons)) return false;

    if (!IsValidPath(start, end)) return false;

    last_amazon_start_pos_ = start;
    last_amazon_end_pos_ = end;

    Bitboard start_mask = Bit(start.row, start.col);
    Bitboard end_mask = Bit(end.row, end.col);

    if (current_player_ == kWhiteAmazon) {
        white_amazons_ = (white_amazons_ & (~start_mask)) | end_mask;
    } else {
        black_amazons_ = (black_amazons_ & (~start_mask)) | end_mask;
    }

    occupied_ = white_amazons_ | black_amazons_ | arrows_;
    current_state_ = { white_amazons_, black_amazons_, arrows_, occupied_ };
    return true;
}

bool GameModel::TryExecuteArrowMove(const Coordinate& amazon_pos, const Coordinate& arrow_pos) {
    if (current_player_ == kEmpty || !IsValidPath(amazon_pos, arrow_pos)) {
        return false;
    }

    Bitboard arrow_mask = Bit(arrow_pos.row, arrow_pos.col);
    arrows_ |= arrow_mask;
    occupied_ = white_amazons_ | black_amazons_ | arrows_;
    current_state_ = { white_amazons_, black_amazons_, arrows_, occupied_ };

    // Record the completed move
    game_record_.push_back({ current_player_, { last_amazon_start_pos_, last_amazon_end_pos_, arrow_pos } });

    SwitchPlayer();
    last_amazon_start_pos_ = { -1, -1 };
    last_amazon_end_pos_ = { -1, -1 };
    return true;
}

void GameModel::MakeMove(const Move& move) {
    move_history_.push_back(move);

    int start_idx = move.start;
    int end_idx = move.end;
    int arrow_idx = move.arrow;

    Bitboard start_bit = (1ULL << start_idx);
    Bitboard end_bit = (1ULL << end_idx);
    Bitboard arrow_bit = (1ULL << arrow_idx);

    int player_layer = (current_player_ == kWhiteAmazon) ? 0 : 1;

    // Update Hash incrementally
    hash_key_ ^= Zobrist::table[player_layer][start_idx];
    hash_key_ ^= Zobrist::table[player_layer][end_idx];
    hash_key_ ^= Zobrist::table[2][arrow_idx];
    hash_key_ ^= Zobrist::black_turn;

    if (current_player_ == kWhiteAmazon) {
        white_amazons_ = (white_amazons_ & (~start_bit)) | end_bit;
    } else {
        black_amazons_ = (black_amazons_ & (~start_bit)) | end_bit;
    }

    arrows_ |= arrow_bit;
    occupied_ = white_amazons_ | black_amazons_ | arrows_;
    current_state_ = { white_amazons_, black_amazons_, arrows_, occupied_ };

    SwitchPlayer();
}

void GameModel::UndoLastMove() {
    if (move_history_.empty()) return;

    const Move last_move = move_history_.back();
    move_history_.pop_back();

    SwitchPlayer(); // Revert to the player who made the move

    int start_idx = last_move.start;
    int end_idx = last_move.end;
    int arrow_idx = last_move.arrow;

    int player_layer = (current_player_ == kWhiteAmazon) ? 0 : 1;

    // Revert Hash
    hash_key_ ^= Zobrist::black_turn;
    hash_key_ ^= Zobrist::table[2][arrow_idx];
    hash_key_ ^= Zobrist::table[player_layer][end_idx];
    hash_key_ ^= Zobrist::table[player_layer][start_idx];

    Bitboard arrow_bit = (1ULL << arrow_idx);
    arrows_ &= ~arrow_bit;

    Bitboard start_bit = (1ULL << start_idx);
    Bitboard end_bit = (1ULL << end_idx);

    if (current_player_ == kWhiteAmazon) {
        white_amazons_ = (white_amazons_ & (~end_bit)) | start_bit;
    } else {
        black_amazons_ = (black_amazons_ & (~end_bit)) | start_bit;
    }

    occupied_ = white_amazons_ | black_amazons_ | arrows_;
    current_state_ = { white_amazons_, black_amazons_, arrows_, occupied_ };
}

bool GameModel::MakeRandomMoveFast(std::mt19937& rng) {
    Move moves[kMaxLegalMoves]; 
    int count = 0;

    Bitboard my_amazons = (current_player_ == kWhiteAmazon) ? white_amazons_ : black_amazons_;
    
    Bitboard amazons_iter = my_amazons;
    while (amazons_iter) {
        int start_idx = PopLSB(amazons_iter);
        Bitboard start_bit = (1ULL << start_idx);

        Bitboard targets = GetQueenMoves(start_idx, occupied_);
        while (targets) {
            int end_idx = PopLSB(targets);
            
            Bitboard temp_occ = (occupied_ & ~start_bit) | (1ULL << end_idx);
            
            Bitboard arrow_targets = GetQueenMoves(end_idx, temp_occ);
            while (arrow_targets) {
                int arrow_idx = PopLSB(arrow_targets);
                
                moves[count].start = static_cast<uint8_t>(start_idx);
                moves[count].end   = static_cast<uint8_t>(end_idx);
                moves[count].arrow = static_cast<uint8_t>(arrow_idx);
                count++;
            }
        }
    }

    if (count == 0) return false;

    std::uniform_int_distribution<int> dist(0, count - 1);
    Move& chosen = moves[dist(rng)];

    int s_idx = chosen.start;
    int e_idx = chosen.end;
    int a_idx = chosen.arrow;
    
    int layer = (current_player_ == kWhiteAmazon) ? 0 : 1;
    Bitboard s_bit = (1ULL << s_idx);
    Bitboard e_bit = (1ULL << e_idx);
    Bitboard a_bit = (1ULL << a_idx);

    hash_key_ ^= Zobrist::table[layer][s_idx];
    hash_key_ ^= Zobrist::table[layer][e_idx];
    hash_key_ ^= Zobrist::table[2][a_idx];
    hash_key_ ^= Zobrist::black_turn;

    if (current_player_ == kWhiteAmazon) {
        white_amazons_ = (white_amazons_ & ~s_bit) | e_bit;
    } else {
        black_amazons_ = (black_amazons_ & ~s_bit) | e_bit;
    }
    arrows_ |= a_bit;
    occupied_ = white_amazons_ | black_amazons_ | arrows_;

    SwitchPlayer();
    
    return true;
}

// -----------------------------------------------------------------------------
// State & UI Helpers
// -----------------------------------------------------------------------------

void GameModel::SwitchPlayer() {
    current_player_ = (current_player_ == kWhiteAmazon) ? kBlackAmazon : kWhiteAmazon;
}

bool GameModel::IsGameOver() const {
	Bitboard player_amazons = (current_player_ == kWhiteAmazon) ? white_amazons_ : black_amazons_;

    while (player_amazons) {
		int start_idx = PopLSB(player_amazons);
		Bitboard start_bit = (1ULL << start_idx);

		Bitboard move_targets = GetQueenMoves(start_idx, occupied_);

        while (move_targets) {
            int end_idx = PopLSB(move_targets);
            Bitboard end_bit = (1ULL << end_idx);
            Bitboard arrow_occupied_mask = (occupied_ ^ start_bit) | end_bit;
            Bitboard arrow_targets = GetQueenMoves(end_idx, arrow_occupied_mask);
            if (arrow_targets != 0) {
                return false; // Found at least one legal move
			}
        }
    }

    return true;
}

CellState GameModel::GetWinner() const {
    if (!IsGameOver()) return kEmpty;
    return (current_player_ == kWhiteAmazon) ? kBlackAmazon : kWhiteAmazon;
}

void GameModel::SearchDirection(int row, int col, int d_row, int d_col,
                                Bitboard occupied_mask, std::vector<Coordinate>& targets_out) const {
    int r = row + d_row;
    int c = col + d_col;

    while (r >= 0 && r < kBoardSize && c >= 0 && c < kBoardSize) {
        Bitboard target_bit = Bit(r, c);
        if (occupied_mask & target_bit) break;
        targets_out.push_back({r, c});
        r += d_row;
        c += d_col;
    }
}

std::vector<Coordinate> GameModel::GetAmazonTargets(const Coordinate& start) const {
    std::vector<Coordinate> targets;
    GenerateQueenMoves(start, occupied_, targets);
    return targets;
}

std::vector<Coordinate> GameModel::GetArrowTargets(const Coordinate& start) const {
    return GetAmazonTargets(start); // Logic is identical to Queen moves
}

void GameModel::GenerateQueenMoves(const Coordinate& start, Bitboard occupied_mask,
                                   std::vector<Coordinate>& targets_out) const {
    targets_out.clear();
    for (int i = 0; i < 8; ++i) {
        SearchDirection(start.row, start.col, kDirections[i][0], kDirections[i][1], occupied_mask, targets_out);
    }
}

uint64_t GameModel::ComputeFullHash() const {
    uint64_t h = 0;
    Bitboard white = current_state_.white_amazons;
    Bitboard black = current_state_.black_amazons;
    Bitboard arrows = current_state_.arrows;

    while (white) {
        int idx = PopLSB(white);
        h ^= Zobrist::table[0][idx];
    }
    while (black) {
        int idx = PopLSB(black);
        h ^= Zobrist::table[1][idx];
    }
    while (arrows) {
        int idx = PopLSB(arrows);
        h ^= Zobrist::table[2][idx];
    }

    if (current_player_ == kBlackAmazon) {
        h ^= Zobrist::black_turn;
    }
    return h;
}

// -----------------------------------------------------------------------------
// Persistence Implementation
// -----------------------------------------------------------------------------

std::string GameModel::MoveToString(const RecordEntry& entry) {
    std::string player_prefix = (entry.player == kWhiteAmazon) ? "W: " : "B: ";
    std::string start = CoordToString(entry.move.GetStartPos());
    std::string end = CoordToString(entry.move.GetEndPos());
    std::string arrow = CoordToString(entry.move.GetArrowPos());

    return player_prefix + start + " - " + end + " @ " + arrow;
}

bool GameModel::CreateSaveDirectoryExists() const {
    std::error_code ec;
    fs::create_directories(kSaveDir, ec);
    if (ec) {
        std::cerr << "Error creating save directory: " << ec.message() << std::endl;
        return false;
    }
    return true;
}

fs::path GameModel::GetSaveFilePath(const std::string& filename) const {
    return fs::path(kSaveDir) / (filename + kSaveExtension);
}

std::vector<std::string> GameModel::ListSaveFiles() const {
    std::vector<std::string> files;

    if (!CreateSaveDirectoryExists()) {
        return files;
    }

    try {
        const size_t ext_len = std::string(kSaveExtension).length();

        for (const auto& entry : fs::directory_iterator(kSaveDir)) {
            if (entry.is_regular_file()) {
                std::string filename = entry.path().filename().string();

                if (filename.length() > ext_len &&
                    filename.substr(filename.length() - ext_len) == kSaveExtension) {
                    files.push_back(filename.substr(0, filename.length() - ext_len));
                }
            }
        }
    } catch (const fs::filesystem_error& e) {
        std::cerr << "Error listing save files: " << e.what() << std::endl;
    }

    std::sort(files.begin(), files.end());
    return files;
}

bool GameModel::SaveGame(const std::string& filename) const {
    if (!CreateSaveDirectoryExists()) {
        std::cerr << "SaveGame Error: Failed to ensure directory exists" << std::endl;
        return false;
    }

    const std::string full_path = GetSaveFilePath(filename).string();
    std::ofstream ofs(full_path, std::ios::binary | std::ios::out);

    if (!ofs.is_open()) {
        std::cerr << "SaveGame Error: Failed to open file for writing: " << full_path
            << " (errno: " << errno << ")." << std::endl;
        return false;
    }

    // 1. Write Binary Data
    int player_id = static_cast<int>(current_player_);
    ofs.write(reinterpret_cast<const char*>(&player_id), sizeof(player_id));
    ofs.write(reinterpret_cast<const char*>(&white_amazons_), sizeof(Bitboard));
    ofs.write(reinterpret_cast<const char*>(&black_amazons_), sizeof(Bitboard));
    ofs.write(reinterpret_cast<const char*>(&arrows_), sizeof(Bitboard));

    // 2. Write Text Data (Move History)
    ofs << "\n";

    size_t history_size = game_record_.size();
    ofs << history_size << "\n";

    for (size_t i = 0; i < history_size; ++i) {
        std::string move_str = MoveToString(game_record_[i]);
        ofs << move_str << "\n";
    }

    ofs.close();

    if (ofs.fail() || ofs.bad()) {
        std::cerr << "SaveGame Error: File stream error." << std::endl;
        return false;
    }

    return true;
}

bool GameModel::LoadGame(const std::string& filename) {
    const std::string full_path = GetSaveFilePath(filename).string();
    std::ifstream ifs(full_path, std::ios::binary | std::ios::in);

    if (!ifs.is_open()) return false;

    // 1. Read Binary Data
    int player_id;
    ifs.read(reinterpret_cast<char*>(&player_id), sizeof(player_id));
    current_player_ = static_cast<CellState>(player_id);

    ifs.read(reinterpret_cast<char*>(&white_amazons_), sizeof(Bitboard));
    ifs.read(reinterpret_cast<char*>(&black_amazons_), sizeof(Bitboard));
    ifs.read(reinterpret_cast<char*>(&arrows_), sizeof(Bitboard));

    // Restore state from binary data
    occupied_ = white_amazons_ | black_amazons_ | arrows_;
    current_state_ = {white_amazons_, black_amazons_, arrows_, occupied_};
    move_history_ = {};
    hash_key_ = ComputeFullHash();

    game_record_.clear();

    // 2. Read Text Data (History)
    // Transition from binary to text: read count
    size_t history_size = 0;
    if (!(ifs >> history_size)) {
        ifs.close();
        return true; // No history or old format, but board is loaded
    }

    std::string temp_line;
    std::getline(ifs, temp_line); // Consume newline after size

    for (size_t i = 0; i < history_size; ++i) {
        if (!std::getline(ifs, temp_line)) {
            break;
        }

        RecordEntry entry;

        if (temp_line.size() > 1 && temp_line[0] == 'W') {
            entry.player = kWhiteAmazon;
        } else if (temp_line.size() > 1 && temp_line[0] == 'B') {
            entry.player = kBlackAmazon;
        } else {
            continue;
        }

        // Expected format: "W: A1 - B2 @ C3" (length >= 3)
        // Adjust substr indices based on exact formatting in MoveToString
        if (temp_line.length() > 3) {
            std::string move_str_part = temp_line.substr(3);
            // Simple parsing assuming fixed width is risky, but matches MoveToString logic
            // A1(0,1) - B2(5,2) @ C3(10,2)
            entry.move.start = StringToCoord(move_str_part.substr(0, 2));
            entry.move.end = StringToCoord(move_str_part.substr(5, 2));
            entry.move.arrow = StringToCoord(move_str_part.substr(10, 2));

            game_record_.push_back(entry);
        }
    }

    ifs.close();
    return true;
}

bool GameModel::DeleteSaveFile(const std::string& filename) {
    fs::path full_path = GetSaveFilePath(filename);
    std::error_code ec;

    fs::remove(full_path, ec);

    if (ec) {
        std::cerr << "Error deleting file: " << ec.message() << std::endl;
        return false;
    }
    return true;
}

bool GameModel::RenameSaveFile(const std::string& old_name, const std::string& new_name) {
    fs::path old_path = GetSaveFilePath(old_name);
    fs::path new_path = GetSaveFilePath(new_name);
    std::error_code ec;

    fs::rename(old_path, new_path, ec);

    if (ec) {
        std::cerr << "Error renaming file: " << ec.message() << std::endl;
        return false;
    }
    return true;
}
