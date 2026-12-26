<center> <font size=8> D-ary Heap </font></center>

使用C++实现的 `D-ary heap` 和基于此开发的 `updatable priority queue` ，参考了[updatable priority queue](https://github.com/Ten0/updatable_priority_queue)。

## 1. 使用

直接引用对应的头文件即可使用。

### 1.1. D-ary heap

```c++
#include "src/d_ary_heap.hpp"

// 构建空的存储int型数据的最大堆，其中每个父节点最多可以有3个子节点。
auto max_heap = custom_cont::createEmptyMaxDHeap<int>(3);
max_heap.push(0);
max_heap.push(1);
// size == 2。
std::size_t size = max_heap.size();
// top_element == 1。
auto top_element = max_heap.top();
max_heap.pop();
max_heap.pop();
// is_empty == true。
bool is_empty = max_heap.empty();
```

### 1.2. Updatable priority queue

```c++
#include <string>
#include "src/priority_queue.hpp"

// 构建空的存储string型数据的最小优先队列，这些数据的优先级用double表示，
// 队列中每个父节点最多可以有2个子节点。
auto min_pri_queue = custom_cont::createEmptyMinPriQueue<std::string, double>();
min_pri_queue.reserve(3);
// 将元素和它的优先级插入队列中。
min_pri_queue.push("A-star", 3.0);
min_pri_queue.push("Dijkstra", 2.0);
min_pri_queue.push("Bellman-Ford", 1.0);
// top_element == "Bellman-Ford"。
auto top_element = min_pri_queue.top();
// contains_RRT == false。
bool contains_RRT = min_pri_queue.contains("RRT");
// pri_Dijkstra == 2.0。
auto& pri_Dijkstra = min_pri_queue.getPriority("Dijkstra");
// pri_Dijkstra == 1.5。
min_pri_queue.updatePriority("Dijkstra", 1.5);
```

## 2. 单元测试

存储于 `test` 文件夹中的测试用例里有更多关于这两个数据结构的使用示例，在执行这些测试用例之前需要先安装[GoogleTest](https://github.com/google/googletest)，再编译并执行 `test_d_ary_heap` 即可。

## 3. benchmark

benchmark 用例存储于 `bench` 文件夹中。第一个用例比较了自定义数据结构和 `std::priority_queue` 执行 `push` 和 `pop` 的耗时（d = 2，GCC 13.3，Release 模式）:

![benchmark](doc/img/different_container0.png)

以下两组表格均取截图中的 CPU 耗时，Pop 耗时由 `benchPushThenPop` 减去 `benchPush` 估算。

| Run-time (ms) | Push x 1000 | Pop x 1000 | Push x 3000 | Pop x 3000 | Push x 5000 | Pop x 5000 | Push x 7000 | Pop x 7000 |
| ----------- | ----------- | ----------- | ----------- | ----------- | ----------- | ----------- | ----------- | ----------- |
| STDPriQueue | 0.13 | 0.37 | 0.44 | 1.25 | 0.86 | 2.24 | 1.14 | 3.25 |
| CustomHeap | 0.15 | 0.28 | 0.51 | 1.03 | 0.98 | 1.81 | 1.30 | 2.69 |
| CustomPriQueue | 0.43 | 0.45 | 1.35 | 1.82 | 2.37 | 3.24 | 3.70 | 4.48 |

下图以 `std::priority_queue` 为基准比较两种自定义容器。

![result](doc/img/different_container1.png)

进一步地，在第二个用例中比较了自定义的`heap`数据结构在`d`不同的情况下执行7000次`push`和`pop`操作所需的时间，结果如下：

![benchmark](doc/img/different_d0.png)

| Run-time (ms) | Push x 7000 | Pop x 7000 |
| ----------- | ----------- | ----------- |
| d = 2 | 1.17 | 2.74 |
| d = 4 | 0.87 | 2.67 |
| d = 6 | 0.78 | 3.01 |
| d = 8 | 0.74 | 3.49 |
| d = 10 | 0.71 | 3.79 |

现在我们以`d = 2`时执行这些操作所需的时间为基准，对比当`d`为不同值时自定义`heap`数据结构的效率：

![benchmark](doc/img/different_d1.png)

我们可以发现当`d`增大的时候执行同样的`push`操作所需的时间减少，而执行`pop`操作所需的时间先略有减少，随后增加。如果想运行这些benchmark用例需要先安装[Benchmark](https://github.com/google/benchmark)，再构建并运行 `compare_different_container` 和 `compare_different_d`。
