#include "m3/core/board.h"

#include <cassert>
#include <cstdlib>
#include <utility>

namespace m3 {

Board::Board(int rows, int cols, int pieceKinds)
    : rows_(rows),
      cols_(cols),
      pieceKinds_(pieceKinds),
      cells_(rows > 0 && cols > 0
                 ? static_cast<std::size_t>(rows) * static_cast<std::size_t>(cols)
                 : 0,
             kEmpty) {
    assert(rows > 0 && cols > 0);
    assert(pieceKinds > 0);
}

void Board::set(int r, int c, PieceType t) {
    assert(inBounds(r, c));
    cells_[static_cast<std::size_t>(r) * static_cast<std::size_t>(cols_) +
           static_cast<std::size_t>(c)] = t;
}

bool Board::swapCells(int r1, int c1, int r2, int c2) {
    if (!inBounds(r1, c1) || !inBounds(r2, c2)) {
        return false;
    }
    const int dr = std::abs(r1 - r2);
    const int dc = std::abs(c1 - c2);
    if (dr + dc != 1) {
        return false;  // 非相邻
    }
    std::swap(cells_[static_cast<std::size_t>(r1) * static_cast<std::size_t>(cols_) +
                     static_cast<std::size_t>(c1)],
              cells_[static_cast<std::size_t>(r2) * static_cast<std::size_t>(cols_) +
                     static_cast<std::size_t>(c2)]);
    return true;
}

}  // namespace m3
