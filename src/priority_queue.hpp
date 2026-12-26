#pragma once

#include "heap_operations.hpp"
#include <unordered_map>

namespace custom_cont {
enum class PriQueueTyp {
    MIN_PRI_QUEUE,
    MAX_PRI_QUEUE
};

namespace detail {
template <typename T, typename TPri>
struct IndexedNode {
    std::pair<T, TPri> value;
    // 指向 unordered_map 中的映射值，rehash 不会使该指针失效。
    std::size_t* position;

    template <typename Element, typename Priority>
    IndexedNode(Element&& element, Priority&& pri, std::size_t* pos)
        : value(std::forward<Element>(element), std::forward<Priority>(pri))
        , position(pos)
    {
    }
};
}

// 元素唯一，支持按元素查询和提高优先级。
template <typename T, typename TPri, typename THash = std::hash<T>,
    typename Compare = detail::RuntimeCompare<TPri>>
class PriQueue {
    template <typename, typename, typename, typename>
    friend class PriQueue;

protected:
    using Node = std::pair<T, TPri>;
    using Entry = detail::IndexedNode<T, TPri>;

    std::size_t d_ { 2 };
    PriQueueTyp typ_ { PriQueueTyp::MAX_PRI_QUEUE };
    Compare cmp_func_;
    std::unordered_map<T, std::size_t, THash> element_to_pos_;
    std::vector<Entry> nodes_;

    auto operations()
    {
        return detail::HeapOperations(nodes_, d_,
            [this](const Entry& a, const Entry& b) {
                return cmp_func_(a.value.second, b.value.second);
            },
            [](const Entry& entry, std::size_t pos) { *entry.position = pos; });
    }

    template <bool perform_chk, bool adjust, typename Element, typename Priority>
    void append(Element&& element, Priority&& pri)
    {
        const std::size_t pos = size();
        auto [it, inserted] = element_to_pos_.try_emplace(element, pos);
        if (!inserted) {
            if constexpr (perform_chk) {
                throw std::logic_error("Element is in the queue!!!");
            }
            return;
        }
        try {
            nodes_.emplace_back(std::forward<Element>(element), std::forward<Priority>(pri), &it->second);
            if constexpr (adjust) {
                operations().siftUp(pos);
            }
        } catch (...) {
            if (nodes_.size() > pos) {
                nodes_.pop_back();
            }
            element_to_pos_.erase(it);
            throw;
        }
    }

public:
    PriQueue(int d, PriQueueTyp typ, Compare cmp_func)
        : d_(detail::checkedArity(d))
        , typ_(typ)
        , cmp_func_(std::move(cmp_func))
    {
    }

    PriQueue(int d, PriQueueTyp typ, Compare cmp_func,
        const std::vector<T>& elements, const std::vector<TPri>& priorities)
        : PriQueue(d, typ, std::move(cmp_func))
    {
        if (elements.size() != priorities.size()) {
            throw std::invalid_argument("Number of elements must be equal to number of priorities!!!");
        }
        if (!elements.empty()) {
            reserve(elements.size());
            for (std::size_t i = 0; i < elements.size(); ++i) {
                append<true, false>(elements[i], priorities[i]);
            }
            operations().build();
        }
    }

    PriQueue()
        : cmp_func_(detail::defaultCompare<TPri, Compare>())
    {
    }

    PriQueue(const PriQueue& other)
        : d_(other.d_)
        , typ_(other.typ_)
        , cmp_func_(other.cmp_func_)
        , element_to_pos_(other.element_to_pos_)
        , nodes_(other.nodes_)
    {
        // 副本中的位置指针必须指向自己的哈希表。
        for (auto& [element, pos] : element_to_pos_) {
            nodes_[pos].position = &pos;
        }
    }

    PriQueue& operator=(const PriQueue& other)
    {
        if (this != &other) {
            *this = PriQueue(other);
        }
        return *this;
    }

    PriQueue(PriQueue&&) = default;
    PriQueue& operator=(PriQueue&&) = default;
    virtual ~PriQueue() = default;

    // 转换为运行时比较器时，位置表和节点一起移动，已有位置指针仍然有效。
    template <typename OtherCompare,
        std::enable_if_t<std::is_convertible_v<OtherCompare, Compare>, int> = 0>
    PriQueue(PriQueue<T, TPri, THash, OtherCompare> other)
        : d_(other.d_)
        , typ_(other.typ_)
        , cmp_func_(std::move(other.cmp_func_))
        , element_to_pos_(std::move(other.element_to_pos_))
        , nodes_(std::move(other.nodes_))
    {
    }

    std::size_t size() const noexcept { return nodes_.size(); }
    bool empty() const noexcept { return nodes_.empty(); }

    void reserve(std::size_t count)
    {
        nodes_.reserve(count);
        element_to_pos_.reserve(count);
    }

    bool contains(const T& element) const
    {
        return element_to_pos_.find(element) != element_to_pos_.end();
    }

    // 默认拒绝重复元素。push<false> 遇到重复元素时保留原节点。
    template <bool perform_chk = true, typename Element, typename Priority>
    void push(Element&& element, Priority&& pri)
    {
        append<perform_chk, true>(std::forward<Element>(element), std::forward<Priority>(pri));
    }

    void updatePriority(const T& element, TPri pri)
    {
        auto it = element_to_pos_.find(element);
        if (it == element_to_pos_.end()) {
            throw std::out_of_range("No such element is present!!!");
        }
        const std::size_t pos = it->second;
        auto& current = nodes_[pos].value.second;
        if (!cmp_func_(current, pri)) {
            throw std::logic_error(typ_ == PriQueueTyp::MIN_PRI_QUEUE
                    ? "Only decrease key operation can be performed in min priority queue!!!"
                    : "Only increase key operation can be performed in max priority queue!!!");
        }
        // 最小队列减小键值和最大队列增大键值都会使节点向根移动。
        operations().siftUp(pos,
            [&](const Entry& parent) { return cmp_func_(parent.value.second, pri); },
            [&] { current = std::move(pri); });
    }

    template <bool perform_chk = true>
    const TPri& getPriority(const T& element) const
    {
        auto it = element_to_pos_.find(element);
        if (perform_chk && it == element_to_pos_.end()) {
            throw std::out_of_range("Unable to find the given node!!!");
        }
        return nodes_[it->second].value.second;
    }

    const T& top() const { return topNode().first; }

    const Node& topNode() const
    {
        if (empty()) {
            throw std::out_of_range("The priority queue is empty!!!");
        }
        return nodes_.front().value;
    }

    void pop()
    {
        auto it = element_to_pos_.find(top());
        operations().pop();
        element_to_pos_.erase(it);
    }

    Node popAndReturn()
    {
        auto it = element_to_pos_.find(top());
        Entry result = operations().template pop<true>();
        element_to_pos_.erase(it);
        return std::move(result.value);
    }
};

template <typename T, typename TPri, typename THash = std::hash<T>, typename Elements, typename Priorities>
auto buildMinPriQueue(int d, Elements&& elements, Priorities&& priorities)
{
    return PriQueue<T, TPri, THash, std::greater<>>(d, PriQueueTyp::MIN_PRI_QUEUE, std::greater<> {},
        std::forward<Elements>(elements), std::forward<Priorities>(priorities));
}

template <typename T, typename TPri, typename THash = std::hash<T>, typename Elements, typename Priorities>
auto buildMaxPriQueue(int d, Elements&& elements, Priorities&& priorities)
{
    return PriQueue<T, TPri, THash, std::less<>>(d, PriQueueTyp::MAX_PRI_QUEUE, std::less<> {},
        std::forward<Elements>(elements), std::forward<Priorities>(priorities));
}

template <typename T, typename TPri, typename THash = std::hash<T>>
auto createEmptyMinPriQueue(int d = 2)
{
    return PriQueue<T, TPri, THash, std::greater<>>(d, PriQueueTyp::MIN_PRI_QUEUE, std::greater<> {});
}

template <typename T, typename TPri, typename THash = std::hash<T>>
auto createEmptyMaxPriQueue(int d = 2)
{
    return PriQueue<T, TPri, THash, std::less<>>(d, PriQueueTyp::MAX_PRI_QUEUE, std::less<> {});
}
}
