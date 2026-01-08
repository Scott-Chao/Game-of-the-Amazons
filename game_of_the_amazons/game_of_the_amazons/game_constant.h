#ifndef GAME_CONSTANT_H_
#define GAME_CONSTANT_H_

// Standard 8 directions for Queen/Amazon movement:
// {d_row, d_col}: N, S, W, E, NW, NE, SW, SE
static constexpr int kDirections[8][2] = {
    {-1, 0}, {1, 0}, {0, -1}, {0, 1},
    {-1, -1}, {-1, 1}, {1, -1}, {1, 1}
};

static constexpr int kMaxLegalMoves = 2500;

#endif  // GAME_CONSTANT_H_