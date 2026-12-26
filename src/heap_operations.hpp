#pragma once

#include <algorithm>
#include <cstddef>
#include <functional>
#include <limits>
#include <stdexcept>
#include <type_traits>
#include <utility>
#include <vector>

namespace custom_cont::detail {
inline std::size_t checkedArity(int d)
{
    if (d < 2) {
        throw std::invalid_argument("D must be at least 2");
    }
    return static_cast<std::size_t>(d);
}

template <typename T>
using RuntimeCompare = std::function<bool(const T&, const T&)>;

template <typename T, typename Compare>
Compare defaultCompare()
{
    if constexpr (std::is_same_v<Compare, RuntimeCompare<T>>) {
        return std::less<T> {};
    } else {
        return Compare {};
    }
}

struct IgnorePosition {
    template <typename Node>
    void operator()(const Node&, std::size_t) const noexcept { }
};

// 两个容器共用的堆调整逻辑。每次填入空位时，可更新队列同步记录节点的新位置。
template <typename Node, typename Compare, typename RecordPosition = IgnorePosition>
class HeapOperations {
    using Position = std::size_t;

    std::vector<Node>& nodes_;
    Position d_;
    Compare compare_;
    RecordPosition record_;

    Position parentCount(Position count) const noexcept
    {
        return count < 2 ? 0 : (count - 2) / d_ + 1;
    }

    void place(Position pos, Node&& value)
    {
        nodes_[pos] = std::move(value);
        record_(nodes_[pos], pos);
    }

    // d >= 2，堆的高度不会超过下标类型的位数。
    struct Path {
        Position steps[std::numeric_limits<Position>::digits];
        Position length = 0;
    };

    // 先找从根到叶子的最优子节点路径，再从叶子向上确定尾节点的落点。
    // 记录路径可以省去回溯时的除法，并在全部比较完成后再移动节点。
    void planDown(Path& path, Position root, Position count, const Node& value)
    {
        Position pos = root;
        const Position parents = parentCount(count);
        while (pos < parents) {
            Position best = pos * d_ + 1;
            const Position end = best + std::min(d_, count - best);
            for (Position child = best + 1; child < end; ++child) {
                if (compare_(nodes_[best], nodes_[child])) {
                    best = child;
                }
            }
            path.steps[path.length++] = best;
            pos = best;
        }
        while (path.length && compare_(nodes_[path.steps[path.length - 1]], value)) {
            --path.length;
        }
    }

    void fill(Position hole, const Path& path, Node&& value)
    {
        for (Position i = 0; i < path.length; ++i) {
            const Position next = path.steps[i];
            place(hole, std::move(nodes_[next]));
            hole = next;
        }
        place(hole, std::move(value));
    }

public:
    HeapOperations(std::vector<Node>& nodes, Position d, Compare compare, RecordPosition record = {})
        : nodes_(nodes)
        , d_(d)
        , compare_(std::move(compare))
        , record_(std::move(record))
    {
    }

    void build()
    {
        for (Position pos = parentCount(nodes_.size()); pos > 0; --pos) {
            Path path;
            planDown(path, pos - 1, nodes_.size(), nodes_[pos - 1]);
            if (path.length) {
                Node value = std::move(nodes_[pos - 1]);
                fill(pos - 1, path, std::move(value));
            }
        }
    }

    void siftUp(Position pos)
    {
        siftUp(pos, [&](const Node& parent) { return compare_(parent, nodes_[pos]); }, [] {});
    }

    // 更新优先级时直接用新值比较，确定目标位置后再改写原节点。
    template <typename CompareParent, typename ApplyUpdate>
    void siftUp(Position pos, CompareParent should_promote, ApplyUpdate update)
    {
        Path path;
        for (Position hole = pos; hole > 0;) {
            const Position parent = (hole - 1) / d_;
            if (!should_promote(nodes_[parent])) {
                break;
            }
            path.steps[path.length++] = parent;
            hole = parent;
        }
        update();
        if (path.length) {
            Node value = std::move(nodes_[pos]);
            fill(pos, path, std::move(value));
        }
    }

    // 调用方已经检查非空。比较完成后才移走堆顶，避免比较器抛异常时破坏位置表。
    template <bool Take = false>
    auto pop()
    {
        Path path;
        planDown(path, 0, nodes_.size() - 1, nodes_.back());
        if constexpr (Take) {
            Node result = std::move(nodes_.front());
            removeRoot(path);
            return result;
        } else {
            removeRoot(path);
        }
    }

private:
    void removeRoot(const Path& path)
    {
        if (nodes_.size() > 1) {
            fill(0, path, std::move(nodes_.back()));
        }
        nodes_.pop_back();
    }
};
}
