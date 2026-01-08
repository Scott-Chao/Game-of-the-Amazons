#include "ai_engine.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstring>
#include <iomanip>
#include <iostream>
#include <limits>
#include <queue>
#include <random>
#include <unordered_map>
#include <unordered_set>

#include "bitboard.h"
#include "game_constant.h"

// -----------------------------------------------------------------------------
// Debug / Profiler Configuration
// -----------------------------------------------------------------------------
#define DEBUG_MCTS 1
#define DEBUG_PROFILE 1

#if DEBUG_MCTS
#define LOG(x) do { std::cerr << x << std::endl; } while(0)
#else
#define LOG(x) do {} while(0)
#endif

// -----------------------------------------------------------------------------
// Profiler
// -----------------------------------------------------------------------------
#if DEBUG_PROFILE
struct SectionTimer {
    const char* name;
    long long total_ns = 0;
    long long calls = 0;

    void add(long long ns) {
        total_ns += ns;
        calls++;
    }

    void print() const {
        if (calls == 0) return;
        std::cerr << "[Profile] " << name
                  << " calls=" << calls
                  << " total_ms=" << (total_ns / 1e6)
                  << " avg_us=" << (total_ns / calls / 1e3)
                  << std::endl;
    }
};

static SectionTimer T_select   = {"Select"};
static SectionTimer T_expand   = {"Expand"};
static SectionTimer T_simulate = {"Simulate"};
static SectionTimer T_uct      = {"UCTSelectChild"};
static SectionTimer T_eval     = {"Evaluate"};
#endif

// -----------------------------------------------------------------------------
// Constants & Globals
// -----------------------------------------------------------------------------

static constexpr int kBoardSize = GameModel::kBoardSize;
static constexpr int kBoardArea = GameModel::kBoardArea;

// Global RNG instance.
std::mt19937 rng(std::random_device{}());

// -----------------------------------------------------------------------------
// Zobrist Initialization
// -----------------------------------------------------------------------------

namespace Zobrist {
    uint64_t table[3][kBoardArea];
    uint64_t black_turn;

    void InitZobrist() {
        std::mt19937_64 rng64(12345);
        for (int i = 0; i < 3; ++i) {
            for (int j = 0; j < kBoardArea; ++j) {
                table[i][j] = rng64();
            }
        }
        black_turn = rng64();
    }
}

// -----------------------------------------------------------------------------
// Evaluation System & Helpers (Encapsulated)
// -----------------------------------------------------------------------------

namespace Evaluation {

// Transposition Table Entry for Evaluation Scores.
struct TTEntry {
    uint64_t key;
    double t1;
    double t2;
    double p1;
    double p2;
    double mob;
    double reg;
    bool valid;
};

static constexpr int kTTSize = 1 << 20;
static constexpr int kTTMask = kTTSize - 1;

// Global TT and Stats for Evaluation
TTEntry g_tt_eval[kTTSize];
static long long g_tt_hit = 0; 
static long long g_tt_total = 0;
static long long g_tt_store = 0;
static long long g_tt_overwrite = 0;

void ClearTT() {
    std::memset(g_tt_eval, 0, sizeof(g_tt_eval));
}

void PrintTTStats() {
    std::cout << std::fixed << std::setprecision(4) 
              << "TT Total     = " << g_tt_total << "\n"
              << "TT Hit       = " << g_tt_hit << ", " << (double)g_tt_hit / g_tt_total << "\n"
              << "TT Store     = " << g_tt_store << ", " << (double)g_tt_store / g_tt_total << "\n"
              << "TT Overwrite = " << g_tt_overwrite << ", " << (double)g_tt_overwrite / g_tt_total << "\n";
}

// Score Range Statistics for Parameter Tuning
struct ScoreStats {
    double min_score = std::numeric_limits<double>::max();
    double max_score = std::numeric_limits<double>::lowest();
    double sum_score = 0.0;
    long count = 0;

    void Update(double score) {
        min_score = std::min(min_score, score);
        max_score = std::max(max_score, score);
        sum_score += score;
        count++;
    }
};

ScoreStats t1_stats[3], t2_stats[3], p1_stats[3], p2_stats[3], m_stats[3], r_stats[3], total_stats[3];

void ClearScoreStats() {
    for (int i = 0; i < 3; ++i) {
        t1_stats[i] = {}; t2_stats[i] = {};
        p1_stats[i] = {}; p2_stats[i] = {};
        m_stats[i] = {}; r_stats[i] = {};
        total_stats[i] = {};
    }
}

void PrintScoreStats() {
    std::cout << "\n-----------------------------------------------------" << std::endl;
    std::cout << "Evaluation Score Statistics (Avg Range for White/Black)" << std::endl;
    std::cout << "-----------------------------------------------------" << std::endl;
    
    const char* phases[] = {"Opening", "Midgame", "Endgame"};
    
    for (int i = 0; i < 3; ++i) {
        std::cout << "Phase: " << phases[i] << std::endl;
        
        auto print_stats = [&](const char* name, const ScoreStats& stats) {
            if (stats.count > 0) {
                std::cout << std::fixed << std::setprecision(2);
                std::cout << "  " << name << ": Count=" << stats.count 
                          << ", Min=" << stats.min_score 
                          << ", Max=" << stats.max_score 
                          << ", Avg=" << stats.sum_score / stats.count 
                          << std::endl;
            } else {
                std::cout << "  " << name << ": No data." << std::endl;
            }
        };

        print_stats("T1 (Queen)  ", t1_stats[i]);
        print_stats("T2 (King)   ", t2_stats[i]);
        print_stats("P1 (Queen)  ", p1_stats[i]);
        print_stats("P2 (King)   ", p2_stats[i]);
        print_stats("M (Mobility)", m_stats[i]);
        print_stats("R (Region)  ", r_stats[i]);
        print_stats("Total", total_stats[i]);
        std::cout << std::endl;
    }
}

// -----------------------------------------------------------------------------
// Core Evaluation Logic
// -----------------------------------------------------------------------------

// BFS to compute minimum distances from multiple sources.
static constexpr int kDistInf = 1000000;

// Queen Move (Ray)
static void ComputeQueenDistance(const Bitboard& occupied, const Bitboard& sources,
    int dist[kBoardArea], int max_depth) {
    std::fill_n(dist, kBoardArea, kDistInf);

    int queue[kBoardArea];
    int head = 0, tail = 0;

    Bitboard source_copy = sources;
    while (source_copy) {
        int idx = PopLSB(source_copy);
        dist[idx] = 0;
        queue[tail++] = idx;
    }

    while (head < tail) {
        int idx = queue[head++];
        int d = dist[idx];
        if (d >= max_depth) continue;
        auto [r, c] = kIndexToCoord[idx];

        for (int dir = 0; dir < 8; ++dir) {
            int dr = kDirections[dir][0];
            int dc = kDirections[dir][1];
            int nr = r + dr;
            int nc = c + dc;

            while (nr >= 0 && nr < kBoardSize && nc >= 0 && nc < kBoardSize) {
                int nidx = nr * kBoardSize + nc;
                if (occupied & (1ULL << nidx)) break;
                if (dist[nidx] > d + 1) {
                    dist[nidx] = d + 1;
                    queue[tail++] = nidx;
                }
                nr += dr; nc += dc;
            }
        }
    }
}

// King Move (Neighbors)
static void ComputeKingDistance(const Bitboard& occupied, const Bitboard& sources,
                         int dist[kBoardArea], int max_depth) {
	std::fill_n(dist, kBoardArea, kDistInf);

    Bitboard visited = sources;
    Bitboard front = sources;
    int d = 0;

    Bitboard temp = sources;
    while (temp) {
        dist[PopLSB(temp)] = 0;
    }

    while (front && d < max_depth) {
        d++;
        Bitboard next_front = 0ULL;
        Bitboard iter = front;

        while (iter) {
            int idx = PopLSB(iter);
			next_front |= kNeighborMasks[idx];
        }

		next_front &= ~occupied;
        next_front &= ~visited;
        if (next_front == 0) break;

		visited |= next_front;
        temp = next_front;
        while (temp) {
            dist[PopLSB(temp)] = d;
		}
        front = next_front;
    }
}

double ComputeQueenTerritoryT1(const GameModel& model,
                               const int distW_q[kBoardArea],
                               const int distB_q[kBoardArea]) {
    constexpr double kEqBase = 0.25;
    const double k_sign = (model.GetCurrentPlayer() == kWhiteAmazon) ? 1.0 : -1.0;
    const double k_eq = kEqBase * k_sign;

    double sum = 0.0;
    for (int i = 0; i < kBoardArea; ++i) {
        int w = distW_q[i];
        int b = distB_q[i];

		if (w == kDistInf && b == kDistInf) {
			continue;
		} else if (w == b) {
			sum += k_eq;
		} else if (b < w) {
			sum += -1.0;
		} else {
			sum += 1.0;
		}
    }
    return sum;
}

double ComputeKingTerritoryT2(const GameModel& model,
                              const int distW_k[kBoardArea],
                              const int distB_k[kBoardArea]) {
    constexpr double kEqBase = 0.25;
    const double k_sign = (model.GetCurrentPlayer() == kWhiteAmazon) ? 1.0 : -1.0;
    const double k_eq = kEqBase * k_sign;

    double sum = 0.0;
    for (int i = 0; i < kBoardArea; ++i) {
        int w = distW_k[i];
        int b = distB_k[i];

		if (w == kDistInf && b == kDistInf) {
			continue;
		} else if (w == b) {
			sum += k_eq;
		} else if (b < w) {
			sum += -1.0;
		} else {
			sum += 1.0;
		}
    }
    return sum;
}

double ComputePositionQueenP1(const int distW_q[kBoardArea],
                              const int distB_q[kBoardArea]) {
    double sum_w = 0.0;
    double sum_b = 0.0;
    
    static const double kPow2[] = {
        1.0, 0.5, 0.25, 0.125, 0.0625, 0.03125, 0.015625, 0.0078125, 0.00390625
    };

    for (int i = 0; i < 64; ++i) {
        int w = distW_q[i];
        int b = distB_q[i];

        if (w < 9) sum_w += kPow2[w]; 
        if (b < 9) sum_b += kPow2[b];
    }
    
    return 2.0 * (sum_w - sum_b);
}

double ComputePositionKingP2(const int distW_k[kBoardArea],
                             const int distB_k[kBoardArea]) {
    double sum = 0.0;
    for (int i = 0; i < 64; ++i) {
        int w = distW_k[i];
        int b = distB_k[i];

		if (w == kDistInf && b == kDistInf) continue;

		double diff = 0.0;
		if (w >= kDistInf) {
			diff = -1.0;
		} else if (b >= kDistInf) {
			diff = 1.0;
		} else {
			diff = double(b - w) / 6.0;
			diff = std::clamp(diff, -1.0, 1.0);
		}
		sum += diff;
    }
    return sum;
}

double ComputeMobility(const GameModel& model) {
    const BitboardState bs = model.GetBitboardState();
    const Bitboard occupied = bs.occupied;

    // collect amazons
    std::vector<int> white, black;
    Bitboard t = bs.white_amazons;
    while (t) {
        int idx = PopLSB(t);
        white.push_back(idx);
    }
    t = bs.black_amazons;
    while (t) {
        int idx = PopLSB(t);
        black.push_back(idx);
    }

    auto CountEmptyNeighbors = [&](int idx, uint64_t occupied) -> int {
		Bitboard neighbors = kNeighborMasks[idx];
		Bitboard empty = neighbors & (~occupied);
        return PopCount(empty);
	};

    auto SideMobility = [&](const std::vector<int>& amazons) -> double {
		double sum = 0.0;
        for (int aidx : amazons) {
            auto [ar, ac] = kIndexToCoord[aidx];
            for (int dir = 0; dir < 8; ++dir) {
                int dr = kDirections[dir][0];
                int dc = kDirections[dir][1];
                int r = ar + dr;
                int c = ac + dc;
                while (r >= 0 && r < 8 && c >= 0 && c < 8) {
                    int tidx = r * 8 + c;
                    if (occupied & (1ULL << tidx)) break;
                    int f_space = CountEmptyNeighbors(tidx, occupied);
					int d = std::max(std::abs(ar - r), std::abs(ac - c));
                    sum += double(f_space) / std::max(1, d);
                    r += dr; c += dc;
                }
            }
        }
        return sum / 4;
    };

    double mobW = SideMobility(white);
    double mobB = SideMobility(black);
    return mobW - mobB;
}

double ComputeRegion(int distW_q[kBoardArea], int distB_q[kBoardArea]) {
    double reg = 0.0;
    for (int i = 0; i < 64; ++i) {
        if (distW_q[i] < kDistInf && distB_q[i] == kDistInf) {
            reg += 1.0;
        }
        else if (distB_q[i] < kDistInf && distW_q[i] == kDistInf) {
            reg -= 1.0;
        }
    }
    return reg;
}

int GetPhaseIndex(const GameModel& model) {
    Bitboard occ = model.GetBitboardState().occupied;
    int count = PopCount(occ);
    if (count <= 24) return 0;
    else if (count <= 40) return 1;
    else return 2;
}

struct ScoreResult {
    double raw_score;
    int phase_index;
};

// Weights for evaluation.
const double w_t1[] = {0.14, 0.50, 0.80};
const double w_t2[] = {0.37, 0.25, 0.10};
const double w_p1[] = {0.13, 0.20, 0.05};
const double w_p2[] = {0.13, 0.20, 0.05};
const double w_m[]  = {0.20, 0.05, 0.00};
const double w_r[]  = {0.20, 0.40, 0.50};

// Main Composite Evaluation.
ScoreResult CalculateCompositeScore(const GameModel& model) {
#if DEBUG_PROFILE
    auto __e0 = std::chrono::high_resolution_clock::now();
#endif

    uint64_t key = model.GetHashKey();
    TTEntry &entry = g_tt_eval[key & kTTMask];
    g_tt_total++;

    int phase = GetPhaseIndex(model);

    if (!entry.valid) {
        g_tt_store++;
    } else if (entry.key != key) {
        g_tt_overwrite++;
    }

    if (entry.valid && entry.key == key) {
        g_tt_hit++;
        t1_stats[phase].Update(entry.t1);
        t2_stats[phase].Update(entry.t2);
        p1_stats[phase].Update(entry.p1);
        p2_stats[phase].Update(entry.p2);
        m_stats[phase].Update(entry.mob);
        r_stats[phase].Update(entry.reg);

        double raw = entry.t1 * w_t1[phase] +
                     entry.t2 * w_t2[phase] +
                     entry.p1 * w_p1[phase] +
                     entry.p2 * w_p2[phase] +
                     entry.mob * w_m[phase] +
                     entry.reg * w_r[phase];

        total_stats[phase].Update(raw);
#if DEBUG_PROFILE
        auto __e1 = std::chrono::high_resolution_clock::now();
        T_eval.add(std::chrono::duration_cast<std::chrono::nanoseconds>(__e1 - __e0).count());
#endif
        return { raw, phase };
    }

    // Compute Features
    BitboardState bs = model.GetBitboardState();
    Bitboard occ = bs.occupied;

    int distW_q[64], distB_q[64];
    int distW_k[64], distB_k[64];

    ComputeQueenDistance(occ, bs.white_amazons, distW_q, 32);
    ComputeQueenDistance(occ, bs.black_amazons, distB_q, 32);
    ComputeKingDistance(occ, bs.white_amazons, distW_k, 32);
    ComputeKingDistance(occ, bs.black_amazons, distB_k, 32);

    double t1 = ComputeQueenTerritoryT1(model, distW_q, distB_q);
    double t2 = ComputeKingTerritoryT2(model, distW_k, distB_k);
    double p1 = ComputePositionQueenP1(distW_q, distB_q);
    double p2 = ComputePositionKingP2(distW_k, distB_k);
    double mob = ComputeMobility(model);
    double reg = ComputeRegion(distW_q, distB_q);

    t1_stats[phase].Update(t1);
    t2_stats[phase].Update(t2);
    p1_stats[phase].Update(p1);
    p2_stats[phase].Update(p2);
    m_stats[phase].Update(mob);
    r_stats[phase].Update(reg);

    double raw = w_t1[phase] * t1 +
                 w_t2[phase] * t2 +
                 w_p1[phase] * p1 +
                 w_p2[phase] * p2 +
                 w_m[phase] * mob +
                 w_r[phase] * reg;

    total_stats[phase].Update(raw);

    // Cache result
    entry.key = key;
    entry.t1 = t1;
    entry.t2 = t2;
    entry.p1 = p1;
    entry.p2 = p2;
    entry.mob = mob;
    entry.reg = reg;
    entry.valid = true;

#if DEBUG_PROFILE
    auto __e1 = std::chrono::high_resolution_clock::now();
    T_eval.add(std::chrono::duration_cast<std::chrono::nanoseconds>(__e1 - __e0).count());
#endif

    return { raw, phase };
}

} // namespace Evaluation

// -----------------------------------------------------------------------------
// MCTS Move Generation & Heuristics (Auxiliary)
// -----------------------------------------------------------------------------

namespace MctsAux {

// Checks if the 'mover' player will cause all of their amazons to become isolated
// (unable to move) after executing the given move.
// Isolation occurs if no amazon has a legal ray move in any direction.
// NOTE: This function temporarily modifies the state and then undoes the move.
bool CheckMoveForSelfIsolation(GameModel& state, const Move& move, CellState mover_player) {
    // Apply move and record the state's hash key for undo.
    state.MakeMove(move);

    Move temp_buffer[kMaxLegalMoves];
	int opponent_move_count = state.GenerateLegalMoves(temp_buffer);
    if (opponent_move_count == 0) {
        state.UndoLastMove();
        return false;
    }

    bool has_legal_move = false;
    const BitboardState bs = state.GetBitboardState();
    Bitboard amazons = (mover_player == kWhiteAmazon) ? bs.white_amazons : bs.black_amazons;
    Bitboard occupied = bs.occupied;

    // Check each amazon of the mover for at least one legal ray move.
    Bitboard current_amazon = amazons;
    while (current_amazon) {
        int amazon_idx = PopLSB(current_amazon);
        auto [r, c] = kIndexToCoord[amazon_idx];

        for (int d = 0; d < 8; ++d) {
            int dr = kDirections[d][0];
            int dc = kDirections[d][1];
            int nr = r + dr, nc = c + dc;

            // Check along the ray
            if (nr >= 0 && nr < kBoardSize && nc >= 0 && nc < kBoardSize) {
                int nidx = nr * kBoardSize + nc;
                if ((occupied & (1ULL << nidx)) == 0) {
                    has_legal_move = true;
                    // Early exit from all loops once one legal move is found for any amazon
                    goto END_ISOLATION_CHECK; 
                }
            }
        }
    }

END_ISOLATION_CHECK:
    // Restore the board state
    state.UndoLastMove();
    
    // If no amazon has a legal move (has_legal_move == false), then it is self-isolation.
    return !has_legal_move;
}

} // namespace MctsAux

// -----------------------------------------------------------------------------
// Helper Functions (Sigmoid, Probability)
// -----------------------------------------------------------------------------

inline double Sigmoid(double x, double scale = 1.0) {
    return 1.0 / (1.0 + std::exp(-x * scale));
}

double ScoreToWinProbability(double score, int phase_index) {
    static constexpr double kScales[3] = {0.10, 0.20, 0.50};
    double scale = kScales[phase_index];
    double p = Sigmoid(score, scale);
    const double eps = 1e-4;
    return std::clamp(p, eps, 1 - eps);
}

// -----------------------------------------------------------------------------
// Memory Pool
// -----------------------------------------------------------------------------

namespace {
static constexpr int kMaxNodes = 3000000;
MCTSNode node_pool[kMaxNodes];
int pool_pointer = 0;

MCTSNode* AllocateNode(const GameModel& s, Move m, MCTSNode* p) {
    if (pool_pointer >= kMaxNodes) return nullptr;
    MCTSNode* node_ptr = &node_pool[pool_pointer++];
    new (node_ptr) MCTSNode(s, m, p);
    return node_ptr;
}

MCTSNode* AllocateNode(GameModel&& s, Move m, MCTSNode* p) {
    if (pool_pointer >= kMaxNodes) return nullptr;
    MCTSNode* node_ptr = &node_pool[pool_pointer++];
    new (node_ptr) MCTSNode(std::move(s), m, p);
    return node_ptr;
}

void ResetPool() {
    for (int i = 0; i < pool_pointer; ++i) {
        node_pool[i].~MCTSNode();
    }
    pool_pointer = 0;
}
} // namespace

// -----------------------------------------------------------------------------
// MCTSNode Implementation
// -----------------------------------------------------------------------------

MCTSNode::MCTSNode() 
	: parent(nullptr), first_child(nullptr), next_sibling(nullptr),
	  visit_count(0), win_score(0), prior_score(0), moves_generated(false) {}

MCTSNode::MCTSNode(const GameModel& s, const Move& m, MCTSNode* p)
	: state(s), move_to_here(m), parent(p), first_child(nullptr), next_sibling(nullptr), 
	  visit_count(0), win_score(0), prior_score(0), moves_generated(false) {}

MCTSNode::MCTSNode(GameModel&& s, const Move& m, MCTSNode* p)
	: state(std::move(s)), move_to_here(m), parent(p), first_child(nullptr), next_sibling(nullptr), 
	  visit_count(0), win_score(0), prior_score(0), moves_generated(false) {}

// -----------------------------------------------------------------------------
// AIEngine Implementation
// -----------------------------------------------------------------------------

MCTSNode* AIEngine::UCTSelectChild(MCTSNode* parent) {
#if DEBUG_PROFILE
    auto __t0 = std::chrono::high_resolution_clock::now();
#endif

    MCTSNode* best_child = nullptr;
    double best_score = -std::numeric_limits<double>::infinity();
    double sqrt_parent_visits = std::sqrt(static_cast<double>(parent->visit_count));

    for (MCTSNode* child = parent->first_child; child != nullptr; child = child->next_sibling) {
        double q_value;
        if (child->visit_count > 0) {
            // Parent perspective: win rate = 1.0 - child's win rate.
            q_value = 1.0 - (child->win_score / static_cast<double>(child->visit_count));
        } else {
            // FPU (First Play Urgency) baseline.
            q_value = 0.5;
        }

        double u_value = kPuctConstant * child->prior_score * sqrt_parent_visits / (1.0 + child->visit_count);
        double puct_score = q_value + u_value;

        if (puct_score > best_score) {
            best_score = puct_score;
            best_child = child;
        }
    }

#if DEBUG_PROFILE
    auto __t1 = std::chrono::high_resolution_clock::now();
    T_uct.add(std::chrono::duration_cast<std::chrono::nanoseconds>(__t1 - __t0).count());
#endif
    return best_child;
}

MCTSNode* AIEngine::Select(MCTSNode* node) {
#if DEBUG_PROFILE
    auto __t0 = std::chrono::high_resolution_clock::now();
#endif

    while (true) {
        if (!node->IsFullyExpanded()) {
            break;
        }

        if (node->first_child == nullptr) {
            break;
        }

        MCTSNode* child = UCTSelectChild(node);
        if (child == nullptr) break;
        node = child;
    }

#if DEBUG_PROFILE
    auto __t1 = std::chrono::high_resolution_clock::now();
    T_select.add(std::chrono::duration_cast<std::chrono::nanoseconds>(__t1 - __t0).count());
#endif
    return node;
}

MCTSNode* AIEngine::Expand(MCTSNode* node) {
#if DEBUG_PROFILE
    auto __t0 = std::chrono::high_resolution_clock::now();
#endif

    if (!node->moves_generated) {
        Move move_buffer[kMaxLegalMoves];
		int move_count = node->state.GenerateLegalMoves(move_buffer);

        if (move_count > 0) {
			std::shuffle(move_buffer, move_buffer + move_count, rng);
			node->untried_moves.assign(move_buffer, move_buffer + move_count);
        }

        node->moves_generated = true;
    }

    if (node->untried_moves.empty()) {
        return node;
	}

	Move move_to_expand = node->untried_moves.back();
	node->untried_moves.pop_back();

	GameModel new_state = node->state;
	new_state.MakeMove(move_to_expand);

    MCTSNode* new_child = AllocateNode(std::move(new_state), move_to_expand, node);
    if (!new_child) return node;

	new_child->next_sibling = node->first_child;
    node->first_child = new_child;

    // Initial Scoring (Prior)
    if (new_child->state.IsGameOver()) {
        new_child->prior_score = 1.0;
    } else {
        Evaluation::ScoreResult eval = Evaluation::CalculateCompositeScore(new_child->state);
        double raw_score = eval.raw_score;

        // Prior is Parent's perspective on this move.
        // Eval returns White - Black.
        double parent_view_score;
        if (node->state.GetCurrentPlayer() == kBlackAmazon) {
            // Parent is Black. Eval (W-B) is negative if Black winning.
            // We want positive prior for Black advantage.
            parent_view_score = -raw_score;
        } else {
            // Parent is White. Eval (W-B) is positive if White winning.
            parent_view_score = raw_score;
        }

        new_child->prior_score = ScoreToWinProbability(parent_view_score, eval.phase_index);
    }

    if (node->untried_moves.empty()) {
        std::vector<Move>().swap(node->untried_moves);
    }

#if DEBUG_PROFILE
    auto __t1 = std::chrono::high_resolution_clock::now();
    T_expand.add(std::chrono::duration_cast<std::chrono::nanoseconds>(__t1 - __t0).count());
#endif
    return new_child;
}

static constexpr int kMaxRolloutDepth = 8;

double AIEngine::Simulate(const GameModel& start_state) {
#if DEBUG_PROFILE
    auto __t0 = std::chrono::high_resolution_clock::now();
#endif
    GameModel state = start_state;
    CellState root_player = state.GetCurrentPlayer();
    int depth = 0;
    bool game_ended = false;

    while (depth < kMaxRolloutDepth) {
		if (!state.MakeRandomMoveFast(rng)) {
			game_ended = true;
			break;
		}
        depth++;
    }

    double result;
    if (game_ended) {
        result = (state.GetWinner() == root_player) ? 1.0 : 0.0;
    } else {
        Evaluation::ScoreResult eval = Evaluation::CalculateCompositeScore(state);
        double score = eval.raw_score;
        if (root_player == kBlackAmazon) score = -score;
        result = ScoreToWinProbability(score, eval.phase_index);
    }

#if DEBUG_PROFILE
    auto __t1 = std::chrono::high_resolution_clock::now();
    T_simulate.add(std::chrono::duration_cast<std::chrono::nanoseconds>(__t1 - __t0).count());
#endif
    return result;
}

void AIEngine::Backpropagate(MCTSNode* node, double result) {
    MCTSNode* current = node;
    while (current != nullptr) {
        current->visit_count++;
        current->win_score += result;
        result = 1.0 - result;
        current = current->parent;
    }
}

MCTSNode* AIEngine::MostVisitedChild(MCTSNode* parent) {
    MCTSNode* best_child = nullptr;
    int max_visits = -1;
    for (MCTSNode* child = parent->first_child; child != nullptr; child = child->next_sibling) {
        if (child->visit_count > max_visits) {
            max_visits = child->visit_count;
            best_child = child;
        }
    }
    return best_child;
}

Move AIEngine::FindBestMove(const GameModel& model, int time_limit_ms) {
    ResetPool();
    Evaluation::ClearScoreStats();

    Move dummy_move = {};
    MCTSNode* root = AllocateNode(model, dummy_move, nullptr);

    auto start_time = std::chrono::high_resolution_clock::now();
    int iterations = 0;

    while (true) {
        auto current_time = std::chrono::high_resolution_clock::now();
        auto elapsed_ms = std::chrono::duration_cast<std::chrono::milliseconds>(current_time - start_time).count();
        if (elapsed_ms >= time_limit_ms) break;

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
    Evaluation::PrintScoreStats(); // Uncomment to view detailed stats
    Evaluation::PrintTTStats();

#if DEBUG_PROFILE
std::cerr << "\n==== MCTS Profiling ====\n";
T_select.print();
T_uct.print();
T_expand.print();
T_simulate.print();
T_eval.print();
std::cerr << "========================\n";
#endif

    MCTSNode* best_child = MostVisitedChild(root);
    if (best_child != nullptr) {
        return best_child->move_to_here;
    }
    return { {-1, -1}, {-1, -1}, {-1, -1} };
}