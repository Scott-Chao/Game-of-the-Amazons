#ifndef BITBOARD_H_
#define BITBOARD_H_

#include <cstdint>
#include <iostream>

#ifdef _MSC_VER
#include <intrin.h>
#endif

// Type alias for a 64-bit unsigned integer representing the 8x8 board.
using Bitboard = uint64_t;

// -----------------------------------------------------------------------------
// Global Constants & Precomputed Data (Defined in .cpp)
// -----------------------------------------------------------------------------

// Precomputed ray masks for efficient move generation.
extern Bitboard kRayMasks[64][8];
// Function to initialize ray masks (called once at startup).
void InitRayMasks();

// Precomputed neighbor masks for each square.
extern Bitboard kNeighborMasks[64];
// Function to initialize neighbor masks (called once at startup).
void InitNeighborMasks();

// Snapshot of the board state using bitboards.
struct BitboardState {
    Bitboard white_amazons;
    Bitboard black_amazons;
    Bitboard arrows;
    Bitboard occupied;  // Union of all three above.
};

// -----------------------------------------------------------------------------
// Bit Manipulation Helpers
// -----------------------------------------------------------------------------

// Converts a 2D board coordinate (row, col) into a 0-based bit index (0..63).
inline constexpr int CoordToBitIndex(int row, int col) {
    return row * 8 + col;
}

// Converts a bit index (0..63) back to 2D board coordinates.
inline constexpr void BitIndexToCoord(int index, int* row, int* col) {
    *row = index / 8;
    *col = index % 8;
}

// Returns a bitboard with a single bit set at the given coordinate.
inline constexpr Bitboard Bit(int row, int col) {
    return 1ULL << CoordToBitIndex(row, col);
}

// Finds the index of the Least Significant Bit (LSB) and clears it from the board.
// Returns the index (0-63) that was popped.
inline int PopLSB(Bitboard& board) {
    unsigned long index;
    #ifdef _MSC_VER
    _BitScanForward64(&index, board);
    #else
    // GCC/Clang built-in function to count trailing zeros (ctz).
    index = __builtin_ctzll(board); 
    #endif
    board &= (board - 1);  // Clear the LSB.
    return static_cast<int>(index);
}

// Finds the index of the Least Significant Bit (LSB) without clearing it.
// Returns the index (0-63). Assumes board is non-zero.
inline int FindLSBIndex(Bitboard board) {
    unsigned long index;
    #ifdef _MSC_VER
    _BitScanForward64(&index, board);
    #else
    index = __builtin_ctzll(board);
    #endif
    return static_cast<int>(index);
}

// Finds the index of the Most Significant Bit (MSB).
// Returns the index (0-63). Assumes board is non-zero.
inline int FindMSBIndex(Bitboard board) {
    unsigned long index;
    #ifdef _MSC_VER
    _BitScanReverse64(&index, board);
    #else
    // GCC/Clang built-in function to count leading zeros (clz).
    index = 64 - 1 - __builtin_clzll(board);
    #endif
    return static_cast<int>(index);
}

// Returns the number of set bits (population count) in a bitboard.
inline int PopCount(Bitboard board) {
#ifdef _MSC_VER
    return static_cast<int>(__popcnt64(board));
#else
    return __builtin_popcountll(board);
#endif
}

#endif  // BITBOARD_H_