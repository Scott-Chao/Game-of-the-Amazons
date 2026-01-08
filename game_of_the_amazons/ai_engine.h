#ifndef AI_ENGINE_H_
#define	AI_ENGINE_H_

#include "game_model.h"
#include <vector>
#include <chrono>
#include <random>

extern std::mt19937 rng;

namespace Zobrist {
	extern uint64_t table[3][GameModel::kBoardSize * GameModel::kBoardSize];
	extern uint64_t black_turn;

	void InitZobrist();
}

// Node used by the Monte Carlo Tree Search (MCTS).
// Each node stores a game state reached by the move that led here.
struct MCTSNode {
	GameModel state;          // Game state at this node
	Move move_to_here;        // Move applied to reach this node from parent
	MCTSNode* parent;         // Parent node (nullptr for root)
	std::vector<MCTSNode*> children; // Child nodes

	int visit_count = 0;         // Number of times this node has been visited
	double win_score = 0.0;        // Accumulated score (from the perspective of the node's player)
	double prior_score = 0.0;

	std::vector<Move> untried_moves;
	
	MCTSNode() = default;

	MCTSNode(const GameModel& s, const Move& m, MCTSNode* p) 
		: state(s), move_to_here(m), parent(p) {
		untried_moves = state.GenerateLegalMoves();
		if (!untried_moves.empty()) {
			std::shuffle(untried_moves.begin(), untried_moves.end(), rng);
		}
	}

	~MCTSNode() { }

	bool IsFullyExpanded() const {
		return untried_moves.empty();
	}
};

// Simple MCTS-based AI engine interface.
// FindBestMove runs MCTS for a bounded time and returns the most visited child move.
class AIEngine {
public:
	// Run MCTS for approximately time_limit_ms milliseconds and return chosen Move.
	Move FindBestMove(const GameModel& model, int time_limit_ms);

private:
	// UCT exploration constant
	static constexpr double kUctConstant = 1.41421356;

	// Core MCTS pipeline steps
	MCTSNode* Select(MCTSNode* node);
	MCTSNode* Expand(MCTSNode* node);
	double Simulate(const GameModel& initial_state);
	void Backpropagate(MCTSNode* node, double result);

	// Utility selection/evaluation helpers
	MCTSNode* UCTSelectChild(MCTSNode* parent);
	MCTSNode* MostVisitedChild(MCTSNode* parent);
};

#endif // !AI_ENGINE_H_
