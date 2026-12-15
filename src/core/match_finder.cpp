#include "m3/core/match_finder.h"

namespace m3 {
namespace {

// 单行内扫出所有长度 >= 3 的同色连段
void collectRunsInRow(const Board& b, int r, std::vector<Match>& out) {
    const int cols = b.cols();
    int c = 0;
    while (c < cols) {
        const PieceType t = b.at(r, c);
        int end = c + 1;
        while (end < cols && b.at(r, end) == t) {
            ++end;
        }
        const int len = end - c;
        if (t != kEmpty && len >= 3) {
            Match m;
            m.type = t;
            m.cells.reserve(static_cast<std::size_t>(len));
            for (int i = c; i < end; ++i) {
                m.cells.push_back(Coord{r, i});
            }
            out.push_back(std::move(m));
        }
        c = end;
    }
}

// 单列内扫出所有长度 >= 3 的同色连段
void collectRunsInCol(const Board& b, int c, std::vector<Match>& out) {
    const int rows = b.rows();
    int r = 0;
    while (r < rows) {
        const PieceType t = b.at(r, c);
        int end = r + 1;
        while (end < rows && b.at(end, c) == t) {
            ++end;
        }
        const int len = end - r;
        if (t != kEmpty && len >= 3) {
            Match m;
            m.type = t;
            m.cells.reserve(static_cast<std::size_t>(len));
            for (int i = r; i < end; ++i) {
                m.cells.push_back(Coord{i, c});
            }
            out.push_back(std::move(m));
        }
        r = end;
    }
}

}  // namespace

std::vector<Match> findMatches(const Board& board) {
    std::vector<Match> out;
    for (int r = 0; r < board.rows(); ++r) {
        collectRunsInRow(board, r, out);
    }
    for (int c = 0; c < board.cols(); ++c) {
        collectRunsInCol(board, c, out);
    }
    return out;
}

bool hasAnyMatch(const Board& board) {
    return !findMatches(board).empty();
}

}  // namespace m3
