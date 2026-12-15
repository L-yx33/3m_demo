#pragma once

#include <cstddef>
#include <functional>
#include <utility>
#include <vector>

namespace m3 {

// 轻量对象池（纯 C++，脱离引擎可单测）。
// 目的：在「同时存活数量有上限、会高频创建/销毁」的热点路径上（棋子节点、消除闪白节点）
// 避免反复分配与回收，同时保留统计（新建数 / 复用数）用于验证池是否真的生效。
//
// 用法：
//   ObjectPool<Foo> pool([]{ return new Foo(); }, [](Foo* o){ o->reset(); }, [](Foo* o){ delete o; });
//   Foo* a = pool.acquire();   // 池空才调用 factory 新建，否则复用空闲对象
//   pool.release(a);           // 先调 reset 清脏状态，再放回空闲表
//
// 约定与注意：
//   - reset / destroy 回调可以为空；
//   - 析构（或 clear）只销毁「还在池里」的空闲对象；已借出的由调用方负责归还/销毁；
//   - 非线程安全（客户端逻辑与渲染都在主线程）。
template <typename T>
class ObjectPool {
public:
    using Factory = std::function<T*()>;
    using Reset = std::function<void(T*)>;
    using Destroy = std::function<void(T*)>;

    explicit ObjectPool(Factory factory, Reset reset = Reset(), Destroy destroy = Destroy())
        : factory_(std::move(factory)), reset_(std::move(reset)), destroy_(std::move(destroy)) {}

    ~ObjectPool() { clear(); }

    ObjectPool(const ObjectPool&) = delete;
    ObjectPool& operator=(const ObjectPool&) = delete;

    // 借出一个对象：优先复用空闲对象，池空才调 factory 新建
    T* acquire() {
        if (free_.empty()) {
            ++created_;
            return factory_();
        }
        T* obj = free_.back();
        free_.pop_back();
        ++reused_;
        return obj;
    }

    // 归还对象：先 reset 清状态再放回空闲表；传 nullptr 是安全空操作
    void release(T* obj) {
        if (!obj) {
            return;
        }
        if (reset_) {
            reset_(obj);
        }
        free_.push_back(obj);
    }

    // 销毁空闲对象（已借出的不受影响）
    void clear() {
        for (T* obj : free_) {
            if (destroy_) {
                destroy_(obj);
            }
        }
        free_.clear();
    }

    std::size_t freeCount() const { return free_.size(); }   // 当前空闲数
    std::size_t createdCount() const { return created_; }    // 累计新建数
    std::size_t reusedCount() const { return reused_; }      // 累计复用数

private:
    Factory factory_;
    Reset reset_;
    Destroy destroy_;
    std::vector<T*> free_;
    std::size_t created_ = 0;
    std::size_t reused_ = 0;
};

}  // namespace m3
