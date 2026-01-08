#ifndef BITBOARD_H_
#define BITBOARD_H_

#include <cstdint>
#include <iostream>

using Bitboard = uint64_t;

extern Bitboard kRayMasks[64][8];

void PrecomputeRayMasks();

struct BitboardState {
    Bitboard white_amazons;
    Bitboard black_amazons;
    Bitboard arrows;
	Bitboard occupied;
};

// Convert a 2D board coordinate (row, col) into a 0-based bit index (0..63).
inline constexpr int CoordToBitIndex(int row, int col) {
    return row * 8 + col;
}

// Convert a bit index (0..63) back to 2D board coordinates.
inline constexpr void BitIndexToCoord(int index, int* row, int* col) {
    *row = index / 8;
    *col = index % 8;
}

// Return a bitboard with a single 1 at the given board coordinate.
inline constexpr Bitboard Bit(int row, int col) {
    return 1ULL << CoordToBitIndex(row, col);
}

inline int PopLSB(Bitboard& board) {
    unsigned long index;
    _BitScanForward64(&index, board);
    board &= (board - 1);
    return static_cast<int>(index);
}

inline int FindLSBIndex(Bitboard board) {
	unsigned long index;
	_BitScanForward64(&index, board);
	return static_cast<int>(index);
}

inline int FindMSBIndex(Bitboard board) {
	unsigned long index;
	_BitScanReverse64(&index, board);
	return static_cast<int>(index);
}

// Print a human-friendly 8x8 representation of the bitboard to stdout.
inline void PrintBitboard(Bitboard board) {
    std::cout << "--- Bitboard ---" << std::endl;
    for (int row = 0; row < 8; ++row) {
        for (int col = 0; col < 8; ++col) {
            // Check if the bit is set at (row, col)
            if (board & Bit(row, col)) {
                std::cout << "1 ";
            } else {
                std::cout << ". ";
            }
        }
        std::cout << std::endl;
    }
    std::cout << "----------------" << std::endl;
}

#endif
