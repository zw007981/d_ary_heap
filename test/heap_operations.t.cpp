#include <gtest/gtest.h>

#include <algorithm>
#include <limits>
#include <map>
#include <memory>
#include <random>
#include <string>
#include <vector>

#include "../src/d_ary_heap.hpp"
#include "../src/priority_queue.hpp"

namespace custom_cont::test_heap_operations {
TEST(HeapOperations, BulkBuildHandlesPartialChildGroupsAndTies)
{
    const std::vector<int> input { 7, 4, 9, 4, 3, 7, 0, 1, 0, 8, 5, 6 };
    for (int d : { 2, 3, 4, 11, 20, std::numeric_limits<int>::max() }) {
        auto min_heap = buildMinDHeap<int>(d, input);
        auto max_heap = buildMaxDHeap<int>(d, std::vector<int>(input));
        auto sorted = input;
        std::sort(sorted.begin(), sorted.end());
        for (std::size_t i = 0; i < sorted.size(); ++i) {
            EXPECT_EQ(min_heap.popAndReturn(), sorted[i]);
            EXPECT_EQ(max_heap.top(), sorted[sorted.size() - i - 1]);
            max_heap.pop();
        }
        EXPECT_THROW(min_heap.popAndReturn(), std::out_of_range);
        EXPECT_THROW(max_heap.top(), std::out_of_range);
        EXPECT_THROW(max_heap.pop(), std::out_of_range);
    }
    EXPECT_THROW(createEmptyMinDHeap<int>(1), std::invalid_argument);
}

TEST(HeapOperations, MoveOnlyNodesAndStatefulComparator)
{
    using Ptr = std::unique_ptr<int>;
    auto compare = [sign = -1](const Ptr& a, const Ptr& b) { return sign * *a < sign * *b; };
    DAryHeap<Ptr, decltype(compare)> heap(3, compare, std::vector<Ptr> {});
    heap.reserve(4);
    for (int x : { 4, 1, 3, 2 }) {
        heap.push(std::make_unique<int>(x));
    }
    heap.pop();
    for (int x : { 2, 3, 4 }) {
        auto node = heap.popAndReturn();
        ASSERT_NE(node, nullptr);
        EXPECT_EQ(*node, x);
    }
}

TEST(HeapOperations, BulkQueueValidatesInputAndPromotesNewMaximum)
{
    const std::vector<int> keys { 0, 1, 2, 3, 4, 5, 6 };
    const std::vector<int> priorities { 2, 3, 1, 7, 6, 5, 4 };
    auto q = buildMaxPriQueue<int, int>(3, keys, priorities);
    EXPECT_EQ(q.top(), 3);
    q.updatePriority(2, 100);
    EXPECT_EQ(q.topNode(), std::make_pair(2, 100));
    EXPECT_THROW(q.updatePriority(2, 100), std::logic_error);
    EXPECT_THROW(q.updatePriority(2, 99), std::logic_error);
    EXPECT_THROW(q.push(2, 0), std::logic_error);
    q.push<false>(2, 0);
    EXPECT_EQ(q.size(), keys.size());
    EXPECT_EQ(q.getPriority<false>(2), 100);
    EXPECT_EQ(q.popAndReturn(), std::make_pair(2, 100));
    EXPECT_FALSE(q.contains(2));
    for (int key : { 3, 4, 5, 6, 1, 0 }) {
        EXPECT_EQ(q.getPriority(key), priorities[key]);
        EXPECT_EQ(q.top(), key);
        q.pop();
    }
    EXPECT_TRUE(q.empty());
    EXPECT_THROW((createEmptyMinPriQueue<int, int>(-1)), std::invalid_argument);
    EXPECT_THROW((buildMaxPriQueue<int, int>(2, keys, std::vector<int> {})), std::invalid_argument);
    EXPECT_THROW((buildMinPriQueue<int, int>(2, std::vector<int> { 1, 1 },
                     std::vector<int> { 3, 4 })),
        std::logic_error);
}

TEST(HeapOperations, PositionPointersSurviveCopyMoveRehashAndSourceDestruction)
{
    auto source = createEmptyMinPriQueue<std::string, int>(4);
    for (int i = 0; i < 256; ++i) {
        source.push(std::to_string(i), 255 - i);
    }
    auto copy = source;
    auto assigned = createEmptyMinPriQueue<std::string, int>();
    assigned.push("old", 1);
    assigned = source;
    copy.updatePriority("0", -1);
    assigned.updatePriority("1", -2);
    EXPECT_EQ(source.getPriority("0"), 255);
    EXPECT_EQ(source.getPriority("1"), 254);
    EXPECT_EQ(source.top(), "255");
    EXPECT_FALSE(assigned.contains("old"));
    while (!source.empty()) {
        source.pop();
    }
    auto moved = std::move(copy);
    source = std::move(assigned);
    moved.reserve(4096);
    EXPECT_EQ(moved.popAndReturn(), std::make_pair(std::string("0"), -1));
    EXPECT_EQ(source.popAndReturn(), std::make_pair(std::string("1"), -2));
    PriQueue<std::string, int> runtime_queue = std::move(moved);
    for (int i = 255; i >= 1; --i) {
        auto key = std::to_string(i);
        EXPECT_EQ(runtime_queue.getPriority(key), 255 - i);
        EXPECT_EQ(runtime_queue.top(), key);
        runtime_queue.pop();
    }
    source.updatePriority("0", -10);
    EXPECT_EQ(source.top(), "0");
}

template <typename Queue, typename Better>
void checkMixedOperations(Queue q, Better better)
{
    std::mt19937 rng(1995);
    std::map<int, int> expected;
    for (int step = 0; step < 1500; ++step) {
        int key = rng() % 100;
        int pri = rng() % 50;
        if (!expected.empty() && rng() % 3 == 0) {
            auto [id, value] = q.popAndReturn();
            ASSERT_EQ(expected.at(id), value);
            expected.erase(id);
            ASSERT_FALSE(q.contains(id));
        } else if (!expected.count(key)) {
            q.push(key, pri);
            expected.emplace(key, pri);
        } else if (better(pri, expected.at(key))) {
            q.updatePriority(key, pri);
            expected.at(key) = pri;
        }
        ASSERT_EQ(q.size(), expected.size());
        if (step % 101 == 0) {
            q.reserve(step + 100);
        }
        for (const auto& [id, value] : expected) {
            ASSERT_EQ(q.getPriority(id), value);
            ASSERT_FALSE(better(value, q.topNode().second));
        }
    }
}

TEST(HeapOperations, MixedOperationsKeepEveryIndexInSync)
{
    for (int d : { 2, 3, 8 }) {
        checkMixedOperations(createEmptyMinPriQueue<int, int>(d), std::less<int> {});
        checkMixedOperations(createEmptyMaxPriQueue<int, int>(d), std::greater<int> {});
    }
}

struct CountedPriority {
    static inline int copies = 0;
    int value;
    explicit CountedPriority(int n)
        : value(n)
    {
    }
    CountedPriority(const CountedPriority& other)
        : value(other.value)
    {
        ++copies;
        if (value < 0) {
            throw std::runtime_error("copy failed");
        }
    }
    CountedPriority(CountedPriority&&) = default;
    CountedPriority& operator=(CountedPriority&&) = default;
    bool operator>(const CountedPriority& other) const { return value > other.value; }
};

TEST(HeapOperations, NoCopiesInHeapAdjustmentAndFailedInsertRollsBack)
{
    CountedPriority::copies = 0;
    auto heap = createEmptyMinDHeap<CountedPriority>();
    auto q = createEmptyMinPriQueue<int, CountedPriority>();
    for (int i = 32; i > 0; --i) {
        heap.push(CountedPriority(i));
        q.push(i, CountedPriority(i));
    }
    for (int i = 1; i <= 32; ++i) {
        EXPECT_EQ(heap.popAndReturn().value, i);
        EXPECT_EQ(q.popAndReturn().second.value, i);
    }
    EXPECT_EQ(CountedPriority::copies, 0);
    q.push(1, CountedPriority(1));
    const CountedPriority bad(-1);
    EXPECT_THROW(q.push(2, bad), std::runtime_error);
    EXPECT_FALSE(q.contains(2));
    EXPECT_EQ(q.size(), 1u);
    q.push(2, CountedPriority(0));
    EXPECT_EQ(q.top(), 2);
}

TEST(HeapOperations, FailedComparisonLeavesPositionsAndPrioritiesIntact)
{
    int budget = 100;
    auto compare = [&](int a, int b) {
        if (--budget == 0) {
            throw std::runtime_error("comparison failed");
        }
        return a > b;
    };
    PriQueue<int, int> q(2, PriQueueTyp::MIN_PRI_QUEUE, compare);
    for (int i = 0; i < 20; ++i) {
        q.push(i, i);
    }
    budget = 2;
    EXPECT_THROW(q.pop(), std::runtime_error);
    budget = 2;
    EXPECT_THROW(q.popAndReturn(), std::runtime_error);
    budget = 2;
    EXPECT_THROW(q.updatePriority(19, -1), std::runtime_error);
    budget = 2;
    EXPECT_THROW(q.push(100, -1), std::runtime_error);
    EXPECT_FALSE(q.contains(100));
    EXPECT_EQ(q.size(), 20u);
    budget = 1000;
    for (int i = 0; i < 20; ++i) {
        EXPECT_EQ(q.getPriority(i), i);
        EXPECT_EQ(q.popAndReturn(), std::make_pair(i, i));
    }
}
}
