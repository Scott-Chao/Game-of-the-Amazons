#include "ai_engine.h"
#include "bitboard.h"
#include "game_constant.h"
#include <iostream>
#include <algorithm>
#include <cmath>
#include <random>
#include <limits>
#include <queue>
#include <array>
#include <unordered_map>

static constexpr int kBoardSize = GameModel::kBoardSize;

// Single RNG instance used by the AI for random playouts and selections
std::mt19937 rng(std::random_device{}());

namespace {
	double history_score[kBoardSize * kBoardSize][kBoardSize * kBoardSize] = { 0 };
	int history_count[kBoardSize * kBoardSize][kBoardSize * kBoardSize] = { 0 };

	void UpdateHistory(const std::vector<Move>& moves, CellState winner, CellState initial_player) {
		double score_delta = 1.0;

		for (const Move& move : moves) {
			int from = kBoardSize * move.StartPos.row + move.StartPos.col;
			int to = kBoardSize * move.EndPos.row + move.EndPos.col;

			history_score[from][to] += score_delta;
			history_count[from][to] += 1;
		}
	}

	double GetHistoryScore(const Move& move) {
		int from = kBoardSize * move.StartPos.row + move.StartPos.col;
		int to = kBoardSize * move.EndPos.row + move.EndPos.col;
		int count = history_count[from][to];

		if (count == 0) return 0.0;
		return history_score[from][to] / count;
	}
}

namespace Zobrist {
	uint64_t table[3][GameModel::kBoardSize * GameModel::kBoardSize];
	uint64_t black_turn;

	void InitZobrist() {
		std::mt19937_64 rng(12345);
		for (int i = 0; i < 3; ++i) {
			for (int j = 0; j < GameModel::kBoardSize * GameModel::kBoardSize; ++j) {
				table[i][j] = rng();
			}
		}
		black_turn = rng();
	}

}

double CalculateKingPositionalScore(const GameModel& model) {
    const BitboardState state = model.GetBitboardState();
    const Bitboard occupied = state.occupied;

    std::array<int, kBoardSize * kBoardSize> dist_white;
    std::array<int, kBoardSize * kBoardSize> dist_black;
    dist_white.fill(-1);
    dist_black.fill(-1);

    std::queue<int> q_white;
    std::queue<int> q_black;

    Bitboard w = state.white_amazons;
    while (w) {
        int idx = FindLSBIndex(w);
        dist_white[idx] = 0;
        q_white.push(idx);
        w &= (w - 1);
    }

    Bitboard b = state.black_amazons;
    while (b) {
        int idx = FindLSBIndex(b);
        dist_black[idx] = 0;
        q_black.push(idx);
        b &= (b - 1);
    }

    auto RunKingBFS = [&](std::queue<int>& q, std::array<int, 64>& dist_map) {
        while (!q.empty()) {
            int curr = q.front();
            q.pop();
            int curr_dist = dist_map[curr];

            if (curr_dist >= 20) continue; 

            for (int dir = 0; dir < 8; ++dir) {
                int r, c;
                BitIndexToCoord(curr, &r, &c);
                int nr = r + kDirections[dir][0];
                int nc = c + kDirections[dir][1];

                if (nr >= 0 && nr < kBoardSize && nc >= 0 && nc < kBoardSize) {
                    int next_idx = nr * kBoardSize + nc;
                    
                    if (occupied & (1ULL << next_idx)) continue;

                    if (dist_map[next_idx] == -1) {
                        dist_map[next_idx] = curr_dist + 1;
                        q.push(next_idx);
                    }
                }
            }
        }
    };

    RunKingBFS(q_white, dist_white);
    RunKingBFS(q_black, dist_black);

    double score_t2 = 0.0;

    for (int i = 0; i < kBoardSize * kBoardSize; ++i) {
        if (occupied & (1ULL << i)) continue;

        int dw = (dist_white[i] == -1) ? 999 : dist_white[i];
        int db = (dist_black[i] == -1) ? 999 : dist_black[i];

        if (dw < db) {
            score_t2 += 1.0 / (1.0 + dw * 0.5); 
        } else if (db < dw) {
            score_t2 -= 1.0 / (1.0 + db * 0.5);
        }
    }

    return score_t2;
}

static constexpr int kMaxDistance = 100;
double CalculateTerritoryScore(const GameModel& model) {
    const BitboardState state = model.GetBitboardState();
    const Bitboard occupied = state.occupied;

    std::array<int, kBoardSize * kBoardSize> dist_white;
    std::array<int, kBoardSize * kBoardSize> dist_black;
    dist_white.fill(-1);
    dist_black.fill(-1);

    std::queue<int> q_white;
    std::queue<int> q_black;

    Bitboard w = state.white_amazons;
    while (w) {
        int idx = FindLSBIndex(w);
        dist_white[idx] = 0;
        q_white.push(idx);
        w &= (w - 1);
    }

    Bitboard b = state.black_amazons;
    while (b) {
        int idx = FindLSBIndex(b);
        dist_black[idx] = 0;
        q_black.push(idx);
        b &= (b - 1);
    }

    auto RunBFS = [&](std::queue<int>& q, std::array<int, 64>& dist_map) {
        while (!q.empty()) {
            int curr = q.front();
            q.pop();
            int curr_dist = dist_map[curr];

            for (int dir = 0; dir < 8; ++dir) {
                int r, c;
                BitIndexToCoord(curr, &r, &c);
                int nr = r + kDirections[dir][0];
                int nc = c + kDirections[dir][1];

                if (nr >= 0 && nr < kBoardSize && nc >= 0 && nc < kBoardSize) {
                    int next_idx = nr * kBoardSize + nc;
                    
                    if (occupied & (1ULL << next_idx)) continue; 

                    if (dist_map[next_idx] == -1) {
                        dist_map[next_idx] = curr_dist + 1;
                        q.push(next_idx);
                    }
                }
            }
        }
    };

    RunBFS(q_white, dist_white);
    RunBFS(q_black, dist_black);

    int territory_w = 0;
    int territory_b = 0;

    for (int i = 0; i < kBoardSize * kBoardSize; ++i) {
        if (occupied & (1ULL << i)) continue;

        int dw = (dist_white[i] == -1) ? 999 : dist_white[i];
        int db = (dist_black[i] == -1) ? 999 : dist_black[i];

		if (dw < db) {
			territory_w++;
		} else if (db < dw) {
			territory_b++;
		}
    }

    return static_cast<double>(territory_w - territory_b);
}

struct TTEntry {
    uint64_t key;
    double score;
    bool valid;
};

static constexpr int kTTSize = 1048576; 
static constexpr int kTTMask = kTTSize - 1;

TTEntry g_tt[kTTSize];

void ClearTT() {
    std::memset(g_tt, 0, sizeof(g_tt));
}

double CalculateTerritoryScoreWithCache(const GameModel& model) {
    uint64_t full_key = model.GetHashKey();
    
    int index = full_key & kTTMask; 
    
    if (g_tt[index].valid && g_tt[index].key == full_key) {
        return g_tt[index].score;
    }

    double score = CalculateTerritoryScore(model);
    
    g_tt[index].key = full_key;
    g_tt[index].score = score;
    g_tt[index].valid = true;
    
    return score;
}

double CalculateMobilityMalus(const GameModel& model) {
    const BitboardState state = model.GetBitboardState();
    const Bitboard occupied = state.occupied;

    auto GetLiberties = [&](Bitboard amazons) -> double {
        double total_liberties = 0;
        
        while (amazons) {
            int idx = FindLSBIndex(amazons);
            amazons &= (amazons - 1);
            
            int r = idx / kBoardSize;
            int c = idx % kBoardSize;
            
            double local_lib = 0;
            for (int dir = 0; dir < 8; ++dir) {
                int nr = r + kDirections[dir][0];
                int nc = c + kDirections[dir][1];
                if (nr >= 0 && nr < kBoardSize && nc >= 0 && nc < kBoardSize) {
                     if (!(occupied & Bit(nr, nc))) {
                         local_lib += 1.0;
                     }
                }
            }
            
            if (local_lib == 0) total_liberties -= 10.0; 
            else if (local_lib == 1) total_liberties -= 5.0;
            else if (local_lib == 2) total_liberties -= 2.0;
            else total_liberties += local_lib * 0.1; 
        }
        return total_liberties;
    };

    double white_m = GetLiberties(state.white_amazons);
    double black_m = GetLiberties(state.black_amazons);

    return white_m - black_m;
}

int GetMoveCount(const GameModel& model) {
    Bitboard occ = model.GetBitboardState().occupied;
    int count = 0;
    while (occ) {
        occ &= (occ - 1);
        count++;
    }
    return count - 8;
}

double CalculateCompositeScore(const GameModel& model) {
    double territory_score_1 = CalculateTerritoryScoreWithCache(model);
    double territory_score_2 = CalculateKingPositionalScore(model);
    double mobility_score = CalculateMobilityMalus(model);

    int move_count = GetMoveCount(model);

    double w_t1, w_t2, w_m;

	if (move_count < 15) {
        w_t1 = 0.1; 
        w_t2 = 1.5;
        w_m  = 3.0;
    } else if (move_count < 35) {
        w_t1 = 1.0;
        w_t2 = 0.8;
        w_m  = 2.0;
    } else {
        w_t1 = 2.5;
        w_t2 = 0.1; 
        w_m  = 0.5;
    }

    std::cout << "T1: " << std::setw(4) << territory_score_1 << "  T2: " << std::setw(4) << territory_score_2 << "  M: " << std::setw(4) << mobility_score << std::endl;

    return (territory_score_1 * w_t1 + territory_score_2 * w_t2 + mobility_score * w_m);
}

double ScoreToWinProbability(double score) {
	// sigmoid
	static constexpr double kScaleFactor = 0.2;
	return 1.0 / (1.0 + std::exp(-kScaleFactor * score));
}

// Select child using the UCT formula. Return a child immediately if unvisited.
MCTSNode* AIEngine::UCTSelectChild(MCTSNode* parent) {
	double best_uct = -std::numeric_limits<double>::infinity();
	MCTSNode* best_child = nullptr;

	CellState player_id = parent->state.GetCurrentPlayer();

	const double log_parent_visits = std::log(parent->visit_count + 1e-6);

	for (MCTSNode* child : parent->children) {
		double win_ratio;
		double exploration_term;

		if (child->visit_count == 0) {
			win_ratio = 1.0 - child->prior_score;
			exploration_term = kUctConstant * std::sqrt(log_parent_visits / 1.0);
		} else {
			win_ratio = (1.0 - (child->win_score / child->visit_count));
			exploration_term = kUctConstant * std::sqrt(log_parent_visits / child->visit_count);
		}

		double uct_score = win_ratio + exploration_term;

		if (uct_score > best_uct) {
			best_uct = uct_score;
			best_child = child;
		}
	}
	
	return best_child;
}

// Memory Pool
static constexpr int kMaxNodes = 2000000;
MCTSNode node_pool[kMaxNodes];
int pool_pointer = 0;

MCTSNode* AllocateNode(const GameModel& s, Move m, MCTSNode* p) {
    if (pool_pointer >= kMaxNodes) return nullptr; 
    
	MCTSNode* node_ptr = &node_pool[pool_pointer++];
	new (node_ptr) MCTSNode(s, m, p);

	return node_ptr;
}

void ResetPool() {
    for (int i = 0; i < pool_pointer; ++i) {
        node_pool[i].~MCTSNode();
    }
    pool_pointer = 0;
}

// Selection: follow UCT until a non-fully-expanded or terminal node is reached.
MCTSNode* AIEngine::Select(MCTSNode* node) {
	while (!node->state.IsGameOver()) {
		if (!node->IsFullyExpanded()) {
			return node;
		}

		if (node->children.empty()) {
			return node;
		}
		MCTSNode* child = UCTSelectChild(node);

		if (child == nullptr) {
			return node;
		}

		node = child;
	}

	return node;
}

bool CompareMovesByHistory(const Move& a, const Move& b) {
    return GetHistoryScore(a) < GetHistoryScore(b);
}

// Expand the node by creating a single child for a randomly chosen legal move.
MCTSNode* AIEngine::Expand(MCTSNode* node) {
    if (node->untried_moves.empty()) {
        return node;
    }

    if (node->visit_count % 10 == 0) {
        std::sort(node->untried_moves.begin(), node->untried_moves.end(), CompareMovesByHistory);
    }

    const Move& move_to_expand = node->untried_moves.back();
    node->untried_moves.pop_back();

	GameModel new_state = node->state;
	new_state.MakeMove(move_to_expand);

    bool is_instant_win = false;

    if (new_state.IsGameOver()) {
        is_instant_win = true;
    }

	MCTSNode* new_child = AllocateNode(new_state, move_to_expand, node);
    if (!new_child) return node;

    node->children.push_back(new_child);

    if (is_instant_win) {
        new_child->prior_score = 1.0;
        new_child->win_score = 100000.0;
        new_child->visit_count = 1000;
    } else {
		double composite_score = CalculateCompositeScore(new_child->state);
		const CellState player_of_new_node = new_child->state.GetCurrentPlayer();
		if (player_of_new_node == kBlackAmazon) {
			composite_score = -composite_score;
		}
		new_child->prior_score = ScoreToWinProbability(composite_score);
    }

    if (node->untried_moves.empty()) {
        std::vector<Move>().swap(node->untried_moves);
    }

	return new_child;
}

template<typename RNG>
int GetRandomBitIndex(Bitboard board, RNG& rng) {
	int indices[4];
	int count = 0;
	while (board) {
		indices[count++] = FindLSBIndex(board);
		board &= (board - 1);
	}
	if (count == 0) return -1;
	std::uniform_int_distribution<int> dist(0, count - 1);
	return indices[dist(rng)];
}

// Simulate a random playout from the given state until terminal and return 1.0 for a win and 0.0 for loss (from initial player's view).
double AIEngine::Simulate(const GameModel& initial_state) {
    GameModel current_state = initial_state;
    CellState initial_player = current_state.GetCurrentPlayer();
    
    static constexpr int kMaxRolloutDepth = 100; 
    int step_count = 0;

    while (step_count++ < kMaxRolloutDepth && !current_state.IsGameOver()) {
        
        CellState current_player = current_state.GetCurrentPlayer();
        Bitboard my_amazons = (current_player == kWhiteAmazon) 
                              ? current_state.GetBitboardState().white_amazons 
                              : current_state.GetBitboardState().black_amazons;
        Bitboard occupied = current_state.GetBitboardState().occupied;

        bool move_found = false;
        Move chosen_move;
        
        for (int retry = 0; retry < 20; ++retry) {
            int start_idx = GetRandomBitIndex(my_amazons, rng);

            std::uniform_int_distribution<int> dir_dist(0, 7);
            int move_dir = dir_dist(rng);
            
            Bitboard move_ray = kRayMasks[start_idx][move_dir];
            Bitboard blockers = move_ray & occupied;
            Bitboard reachable = move_ray;
            if (blockers) {
                int blocker_idx;

                int delta = (kDirections[move_dir][0] * 8 + kDirections[move_dir][1]);
                if (delta > 0) {
                    blocker_idx = FindLSBIndex(blockers);
                } else {
                    blocker_idx = FindMSBIndex(blockers);
                }
            }
            
            int r, c;
            BitIndexToCoord(start_idx, &r, &c);
            int dr = kDirections[move_dir][0];
            int dc = kDirections[move_dir][1];
            
            int max_steps = 0;
            int tr = r + dr; 
            int tc = c + dc;
            while (tr >= 0 && tr < kBoardSize && tc >= 0 && tc < kBoardSize) {
                if (occupied & Bit(tr, tc)) break;
                max_steps++;
                tr += dr; 
                tc += dc;
            }
            
            if (max_steps == 0) continue; 
            
            std::uniform_int_distribution<int> step_dist(1, max_steps);
            int steps = step_dist(rng);
            
            int end_r = r + dr * steps;
            int end_c = c + dc * steps;
            int end_idx = CoordToBitIndex(end_r, end_c);

            Bitboard new_occupied = (occupied & ~(1ULL << start_idx)) | (1ULL << end_idx);
            
            std::uniform_int_distribution<int> arrow_dir_dist(0, 7);
            int arrow_dir = arrow_dir_dist(rng);
            int adr = kDirections[arrow_dir][0];
            int adc = kDirections[arrow_dir][1];
            
            int a_max_steps = 0;
            int ar = end_r + adr;
            int ac = end_c + adc;
            while (ar >= 0 && ar < kBoardSize && ac >= 0 && ac < kBoardSize) {
                if (new_occupied & Bit(ar, ac)) break;
                a_max_steps++;
                ar += adr; 
                ac += adc;
            }
            
            if (a_max_steps == 0) continue; 
            
            int a_steps = std::uniform_int_distribution<int>(1, a_max_steps)(rng);
            int arrow_r = end_r + adr * a_steps;
            int arrow_c = end_c + adc * a_steps;
            
            chosen_move = { 
                {r, c}, 
                {end_r, end_c}, 
                {arrow_r, arrow_c} 
            };
            move_found = true;
            break; 
        }
        
        if (!move_found) {
            break; 
        }

        current_state.MakeMove(chosen_move);
    }

    CellState winner = current_state.GetWinner();
    
    if (winner == kEmpty) {
        double composite_score = CalculateCompositeScore(current_state);
        const CellState player_of_new_node = current_state.GetCurrentPlayer();
        if (player_of_new_node == kBlackAmazon) {
            composite_score = -composite_score;
        }
        return ScoreToWinProbability(composite_score);
    }
    
    if (winner == initial_player) {
        return 1.0;
    } else {
        return 0.0;
    }
}

// double AIEngine::Simulate(const GameModel& initial_state) {
// 	GameModel current_state = initial_state;
// 	CellState initial_player = current_state.GetCurrentPlayer();
// 
// 	static constexpr int kMaxRolloutDepth = 40;
// 	int step_count = 0;
// 
// 	struct MoveRecord { Move m; CellState p; };
// 	std::vector<MoveRecord> simulation_path;
// 	simulation_path.reserve(kMaxRolloutDepth);
// 
// 	while (step_count++ < kMaxRolloutDepth && !current_state.IsGameOver()) {
// 		std::vector<Move> legal_moves = current_state.GenerateLegalMoves();
// 
// 		if (legal_moves.empty()) {
// 			break;
// 		}
// 
// 		// Move best_move = legal_moves[0];
// 		// double best_score = -std::numeric_limits<double>::infinity();
// 		// const CellState current_player = current_state.GetCurrentPlayer();
// 
// 		// for (const Move& move : legal_moves) {
// 		// 	current_state.MakeMove(move);
// 
// 		// 	double composite_score = CalculateTerritoryScore(current_state);
// 
// 		// 	double evaluation_value = (current_player == kWhiteAmazon) 
// 		// 		? composite_score 
// 		// 		: -composite_score;
// 
// 		// 	current_state.UndoLastMove();
// 
// 		// 	if (evaluation_value > best_score) {
// 		// 		best_score = evaluation_value;
// 		// 		best_move = move;
// 		// 	}
// 
// 		// 	if (ScoreToWinProbability(evaluation_value) > 0.9) {
// 		// 		break;
// 		// 	}
// 		// }
// 
// 		const Move* chosen_move = nullptr;
// 
// 		std::uniform_real_distribution<double> rand_01(0.0, 1.0);
// 		double epsilon = 0.15;
// 
// 		if (rand_01(rng) < epsilon) {
// 			std::uniform_int_distribution<size_t> dist(0, legal_moves.size() - 1);
// 			chosen_move = &legal_moves[dist(rng)];
// 		}
// 		else {
// 			double best_score = -1.0;
// 			const Move* best_cand = &legal_moves[0];
// 
// 			std::vector<const Move*> candidates;
// 
// 			for (const Move& move : legal_moves) {
// 				double score = GetHistoryScore(move);
// 				if (score > best_score) {
// 					best_score = score;
// 					candidates.clear();
// 					candidates.push_back(&move);
// 				}
// 				else if (std::abs(score - best_score) < 1e-5) {
// 					candidates.push_back(&move);
// 				}
// 			}
// 
// 			if (!candidates.empty()) {
// 				std::uniform_int_distribution<size_t> cand_dist(0, candidates.size() - 1);
// 				chosen_move = candidates[cand_dist(rng)];
// 			} else {
// 				chosen_move = &legal_moves[0];
// 			}
// 		}
// 
// 		simulation_path.push_back({ *chosen_move, current_state.GetCurrentPlayer() });
// 		current_state.MakeMove(*chosen_move);
// 	}
// 	
// 	CellState winner = current_state.GetWinner();
// 	double final_result_for_initial_player = 0.0;
// 
// 	if (winner == initial_player) {
// 		final_result_for_initial_player = 1.0;
// 	} else if (winner != kEmpty) {
// 		final_result_for_initial_player = 0.0;
// 	} else {
// 		double final_score = CalculateCompositeScore(current_state);
// 		if (initial_player == kBlackAmazon) {
// 			final_score = -final_score;
// 		}
// 		final_result_for_initial_player = ScoreToWinProbability(final_score);
// 		winner = (final_result_for_initial_player > 0.5) ? initial_player
// 			: ((initial_player == kWhiteAmazon) ? kBlackAmazon : kWhiteAmazon);
// 
// 	}
// 
// 	std::vector<Move> moves_to_update;
// 	for (const MoveRecord& record : simulation_path) {
// 		if (record.p == winner) {
// 			moves_to_update.push_back(record.m);
// 		}
// 	}
// 	UpdateHistory(moves_to_update, winner, initial_player);
// 
// 	return final_result_for_initial_player;
// }

// Backpropagate simulation result up the tree, flipping perspective at each parent.
void AIEngine::Backpropagate(MCTSNode* node, double result) {
	MCTSNode* current = node;
	while (current != nullptr) {
		current->visit_count += 1;
		current->win_score += result;
		result = 1.0 - result; // switch perspective for parent
		current = current->parent;
	}
}


// Choose the child with the maximum visit count.
MCTSNode* AIEngine::MostVisitedChild(MCTSNode* parent) {
	MCTSNode* best_child = nullptr;
	int max_visits = -1;

	for (MCTSNode* child : parent->children) {
		if (child->visit_count > max_visits) {
			max_visits = child->visit_count;
			best_child = child;
		}
	}

	return best_child;
}

// Run MCTS loop until time limit is reached and return the most visited child move.
Move AIEngine::FindBestMove(const GameModel& model, int time_limit_ms) {
	ResetPool();
    ClearTT();

	Move dummy_move = {};
	MCTSNode* root = AllocateNode(model, dummy_move, nullptr);

	auto start_time = std::chrono::high_resolution_clock::now();
	int iterations = 0;

	while (true) {
		auto current_time = std::chrono::high_resolution_clock::now();
		auto elapsed_ms = std::chrono::duration_cast<std::chrono::milliseconds>(current_time - start_time).count();

		if (elapsed_ms >= time_limit_ms) {
			break;
		}

		MCTSNode* promising_node = Select(root);

		MCTSNode* node_to_evaluate = promising_node;

		if (!promising_node->state.IsGameOver() && !promising_node->IsFullyExpanded()) {
			node_to_evaluate = Expand(promising_node);
		}

		double result = Simulate(node_to_evaluate->state);

		Backpropagate(node_to_evaluate, result);

		iterations++;
	}

	std::cout << "MCTS completed " << iterations << " iterations in " 
		<< time_limit_ms << " ms." << std::endl;

	MCTSNode* best_child = MostVisitedChild(root);

	Move best_move;
	if (best_child != nullptr) {
		best_move = best_child->move_to_here;
	} else {
		best_move = { {-1, -1}, {-1, -1}, {-1, -1} };
	}

	// delete root;
	return best_move;
}
