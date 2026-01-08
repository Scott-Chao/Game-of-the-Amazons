#ifndef AI_ENGINE_H_
#define AI_ENGINE_H_

#include <chrono>
#include <random>
#include <vector>

#include "game_model.h"

// Zobrist Hashing tables used for transposition tables.
namespace Zobrist {
    extern uint64_t table[3][GameModel::kBoardSize * GameModel::kBoardSize];
    extern uint64_t black_turn;
    void InitZobrist();
}

// Represents a single node in the Monte Carlo Search Tree.
// Stores state information, move history, and statistics.
struct MCTSNode {
    GameModel state;

    Move move_to_here; // The move taken to reach this node.

    MCTSNode* parent = nullptr;
    // std::vector<MCTSNode*> children;
	MCTSNode* first_child = nullptr;
	MCTSNode* next_sibling = nullptr;

    int visit_count = 0;
    double win_score = 0.0;   // Accumulated score
    double prior_score = 0.0; // Heuristic score (Informed Prior) from Expand.

    // Moves that have not yet been expanded into child nodes.
    std::vector<Move> untried_moves;

    // Flag indicating if untried_moves has been populated.
    bool moves_generated = false;

    MCTSNode();

    MCTSNode(const GameModel& s, const Move& m, MCTSNode* p);

    // Constructor optimized for r-value reference (move semantics).
    MCTSNode(GameModel&& s, const Move& m, MCTSNode* p);

    // Destructor (default) - Memory pool handles bulk deallocation.
    ~MCTSNode() = default;

    // Checks if all possible moves from this node have been expanded into children.
    bool IsFullyExpanded() const {
        if (!moves_generated) return false;
        return untried_moves.empty();
    }
};

// The AI Engine implementing Monte Carlo Tree Search (MCTS).
class AIEngine {
 public:
    // Main entry point: runs MCTS for a specified duration and returns the best move.
    Move FindBestMove(const GameModel& model, int time_limit_ms);

 private:
    // Exploration constant for UCT (Upper Confidence Bound applied to Trees).
    // Controls the balance between exploration and exploitation.
    static constexpr double kPuctConstant = 0.8;

    // -------------------------------------------------------------------------
    // MCTS Phases
    // -------------------------------------------------------------------------

    // Phase 1: Selection.
    // Traverse the tree from root to a leaf using UCT policy.
    MCTSNode* Select(MCTSNode* node);

    // Phase 2: Expansion.
    // Add a new child node for an untried move.
    MCTSNode* Expand(MCTSNode* node);

    // Phase 3: Simulation (Rollout).
    // Play random/heuristic moves until the game ends or depth limit reached.
    double Simulate(const GameModel& initial_state);

    // Phase 4: Backpropagation.
    // Propagate the result up the tree, updating visit counts and scores.
    void Backpropagate(MCTSNode* node, double result);

    // -------------------------------------------------------------------------
    // Helpers
    // -------------------------------------------------------------------------

    // Selects the best child node based on the PUCT formula.
    MCTSNode* UCTSelectChild(MCTSNode* parent);

    // Returns the child with the highest visit count (Robust Child) as the final decision.
    MCTSNode* MostVisitedChild(MCTSNode* parent);
};

#endif  // AI_ENGINE_H_