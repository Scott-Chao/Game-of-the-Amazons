#ifndef GAME_MODEL_H_
#define GAME_MODEL_H_

#include <algorithm>
#include <filesystem>
#include <string>
#include <random>
#include <vector>

#include "bitboard.h"

// Enum representing the content of a cell or the player ID.
enum CellState {
    kEmpty = 0,
    kWhiteAmazon = 1,
    kBlackAmazon = 2,
    kArrow = 3
};

// Simple (row, col) coordinate structure.
struct Coordinate {
    int row;
    int col;

    bool operator==(const Coordinate& other) const {
        return row == other.row && col == other.col;
    }
    bool operator!=(const Coordinate& other) const {
        return !(*this == other);
    }
};

// Represents a complete action in the game:
// Move piece from start_pos to end_pos, then shoot an arrow to arrow_pos.
struct Move {
    uint8_t start;
    uint8_t end;
    uint8_t arrow;

	Move() : start(0), end(0), arrow(0) {}

	Move(int start_idx, int end_idx, int arrow_idx)
        : start(static_cast<uint8_t>(start_idx)),
          end(static_cast<uint8_t>(end_idx)),
          arrow(static_cast<uint8_t>(arrow_idx)) {}

    Move(Coordinate start_pos, Coordinate end_pos, Coordinate arrow_pos) {
        start = static_cast<uint8_t>(start_pos.row * 8 + start_pos.col);
        end   = static_cast<uint8_t>(end_pos.row * 8 + end_pos.col);
        arrow = static_cast<uint8_t>(arrow_pos.row * 8 + arrow_pos.col);
    }

    Coordinate GetStartPos() const { return { start / 8, start % 8 }; };
    Coordinate GetEndPos() const { return { end / 8, end % 8 }; };
    Coordinate GetArrowPos() const { return { arrow / 8, arrow % 8 }; };
};

// Records a single turn for game history/replay.
struct RecordEntry {
    CellState player;
    Move move;
};

// Precomputed mapping from bit index to (row, col) coordinate.
extern Coordinate kIndexToCoord[64];
// Initialize the lookup table for bit index to coordinate conversion.
void InitIndexToCoord();

// The core game logic model containing state and rule enforcement.
class GameModel {
 public:
    static constexpr int kBoardSize = 8;
    static constexpr int kBoardArea = 64;

    GameModel();

    // Resets the board to the standard initial configuration.
    void InitializeBoard();

    // -------------------------------------------------------------------------
    // Accessors & State Queries
    // -------------------------------------------------------------------------

    CellState GetCurrentPlayer() const { return current_player_; }
    void SetCurrentPlayer(CellState player_id) { current_player_ = player_id; }

    // Returns the state of a specific cell.
    const CellState GetCellState(int row, int col) const;

    // Returns a snapshot of the raw bitboards.
    BitboardState GetBitboardState() const {
        return {white_amazons_, black_amazons_, arrows_, occupied_};
    }

    uint64_t GetHashKey() const { return hash_key_; }

    // Returns the winner if the game is over, otherwise kEmpty.
    CellState GetWinner() const;

    // Checks if the current player has no legal moves.
    bool IsGameOver() const;

    // -------------------------------------------------------------------------
    // Game Logic & Movement
    // -------------------------------------------------------------------------

    // Executes a full move (Move + Shoot) and updates state/hash.
    void MakeMove(const Move& move);

    // Reverts the last full move executed via MakeMove.
    void UndoLastMove();

    // Performs a fast, random move for MCTS simulations.
    // It selects a Queen move first, then an Arrow shot.
    bool MakeRandomMoveFast(std::mt19937& rng);

    // Generates all legal moves for the current player.
    int GenerateLegalMoves(Move* moves_buffer) const;

    // Validates if a path between start and end is unobstructed (Queen move).
    bool IsValidPath(const Coordinate& start, const Coordinate& end) const;

    // Functions to execute/revert partial moves (primarily for UI/Controller).
    // Returns true if the partial move is valid and executed.
    bool TryExecuteAmazonMove(const Coordinate& start, const Coordinate& end);
    bool TryExecuteArrowMove(const Coordinate& amazon_pos, const Coordinate& arrow_pos);

    // Helpers to get potential targets for UI highlighting.
    std::vector<Coordinate> GetAmazonTargets(const Coordinate& start) const;
    std::vector<Coordinate> GetArrowTargets(const Coordinate& start) const;

    // Switches the current player turn.
    void SwitchPlayer();

    // Recomputes the Zobrist hash from scratch (slow, used for verification/init).
    uint64_t ComputeFullHash() const;

    // -------------------------------------------------------------------------
    // Persistence (Save/Load)
    // -------------------------------------------------------------------------
    
    // Saves the current game state (binary) and history (text) to a file.
    bool SaveGame(const std::string& filename) const;
    
    // Loads game state from a file.
    bool LoadGame(const std::string& filename);
    
    // Deletes a save file.
    bool DeleteSaveFile(const std::string& filename);
    
    // Renames a save file.
    bool RenameSaveFile(const std::string& old_name, const std::string& new_name);
    
    // Lists all valid save files (without extension).
    std::vector<std::string> ListSaveFiles() const;

    // Returns the human-readable move history.
    const std::vector<RecordEntry>& GetGameRecord() const { return game_record_; }

    // Helper: Formats a move struct into a string.
    static std::string MoveToString(const RecordEntry& entry);

 private:
    // Internal helper to get all queen moves from a position using bitboards.
    Bitboard GetQueenMoves(int start_idx, Bitboard occupied_mask) const;

    // Helper for generating moves in a specific direction.
    void SearchDirection(int row, int col, int d_row, int d_col,
                         Bitboard occupied_mask,
                         std::vector<Coordinate>& targets_out) const;
                         
    void GenerateQueenMoves(const Coordinate& start, Bitboard occupied_mask,
                            std::vector<Coordinate>& targets_out) const;

    // Helper: Creates the save directory if it doesn't exist.
    bool CreateSaveDirectoryExists() const;

    // Helper: Constructs the full file path.
    std::filesystem::path GetSaveFilePath(const std::string& filename) const;

    // -------------------------------------------------------------------------
    // Data Members
    // -------------------------------------------------------------------------

    Bitboard white_amazons_;
    Bitboard black_amazons_;
    Bitboard arrows_;
    Bitboard occupied_;

    // Cached struct representation for easier access by AI.
    BitboardState current_state_;

    CellState current_player_ = kWhiteAmazon;
    uint64_t hash_key_;

    // History stack for Undo functionality (internal AI use).
    std::vector<Move> move_history_;

    // Full game record including player info (for display/save).
    std::vector<RecordEntry> game_record_;

    // Tracks the intermediate state for UI-driven partial moves.
    Coordinate last_amazon_start_pos_;
    Coordinate last_amazon_end_pos_;

    static constexpr const char* kSaveDir = "saves";
    static constexpr const char* kSaveExtension = ".dat";
};

#endif  // GAME_MODEL_H_