#pragma once

#include <cstdint>

namespace m3 {

// 确定性随机源（xorshift32）。
// 目的有二：
//   1) 单测可复现 —— 同一个 seed + 同一操作序列必然得到同一个棋盘；
//   2) 服务端可用「相同 seed + 相同操作序列」复算客户端上报的分数（防作弊）。
// 因此本类绝不使用 std::rand / 时间种子 / 未定义行为的随机实现。
class BoardRng {
public:
    explicit BoardRng(std::uint32_t seed = 0x9E3779B9u)
        : state_(seed == 0 ? 0x9E3779B9u : seed) {}

    std::uint32_t next() {
        std::uint32_t x = state_;
        x ^= x << 13;
        x ^= x >> 17;
        x ^= x << 5;
        state_ = x;
        return x;
    }

    // 返回 [0, bound) 内的值；bound == 0 时返回 0
    std::uint32_t range(std::uint32_t bound) {
        return bound == 0 ? 0u : next() % bound;
    }

private:
    std::uint32_t state_;
};

}  // namespace m3
