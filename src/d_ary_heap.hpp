#pragma once

#include "heap_operations.hpp"

namespace custom_cont {
// 工厂使用具体的比较器类型。显式写 DAryHeap<T> 时仍支持运行时指定比较器。
template <typename T, typename Compare = detail::RuntimeCompare<T>>
class DAryHeap {
    template <typename, typename>
    friend class DAryHeap;

protected:
    std::size_t d_ { 2 };
    Compare cmp_func_;
    std::vector<T> nodes_;

    auto operations()
    {
        return detail::HeapOperations(nodes_, d_, std::ref(cmp_func_));
    }

public:
    template <typename Nodes>
    DAryHeap(int d, Compare cmp_func, Nodes&& nodes)
        : d_(detail::checkedArity(d))
        , cmp_func_(std::move(cmp_func))
        , nodes_(std::forward<Nodes>(nodes))
    {
        operations().build();
    }

    DAryHeap()
        : cmp_func_(detail::defaultCompare<T, Compare>())
    {
    }
    DAryHeap(const DAryHeap&) = default;
    DAryHeap(DAryHeap&&) = default;
    DAryHeap& operator=(const DAryHeap&) = default;
    DAryHeap& operator=(DAryHeap&&) = default;
    virtual ~DAryHeap() = default;

    // 兼容将工厂结果存入 DAryHeap<T> 的用法，无需重新建堆。
    template <typename OtherCompare,
        std::enable_if_t<std::is_convertible_v<OtherCompare, Compare>, int> = 0>
    DAryHeap(DAryHeap<T, OtherCompare> other)
        : d_(other.d_)
        , cmp_func_(std::move(other.cmp_func_))
        , nodes_(std::move(other.nodes_))
    {
    }

    std::size_t size() const noexcept { return nodes_.size(); }
    bool empty() const noexcept { return nodes_.empty(); }
    void reserve(std::size_t count) { nodes_.reserve(count); }

    template <typename TNode>
    void push(TNode&& node)
    {
        nodes_.push_back(std::forward<TNode>(node));
        try {
            operations().siftUp(size() - 1);
        } catch (...) {
            nodes_.pop_back();
            throw;
        }
    }

    const T& top() const
    {
        if (empty()) {
            throw std::out_of_range("The D-ary heap is empty!!!");
        }
        return nodes_.front();
    }

    void pop()
    {
        if (empty()) {
            throw std::out_of_range("The D-ary heap is empty!!!");
        }
        operations().pop();
    }

    T popAndReturn()
    {
        if (empty()) {
            throw std::out_of_range("The D-ary heap is empty!!!");
        }
        return operations().template pop<true>();
    }
};

template <typename T, typename Nodes>
auto buildMinDHeap(int d, Nodes&& nodes)
{
    return DAryHeap<T, std::greater<T>>(d, std::greater<T> {}, std::forward<Nodes>(nodes));
}

template <typename T, typename Nodes>
auto buildMaxDHeap(int d, Nodes&& nodes)
{
    return DAryHeap<T, std::less<T>>(d, std::less<T> {}, std::forward<Nodes>(nodes));
}

template <typename T>
auto createEmptyMinDHeap(int d = 2)
{
    return buildMinDHeap<T>(d, std::vector<T> {});
}

template <typename T>
auto createEmptyMaxDHeap(int d = 2)
{
    return buildMaxDHeap<T>(d, std::vector<T> {});
}
}
