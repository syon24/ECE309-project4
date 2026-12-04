# Final Project Design Log
**Author:** <Seth Yon> · **P2 code used:** <instructor reference> · **P3 code used:** <instructor reference>
**Tools used:** <Tools Used: C++ compiler, CMake, AddressSanitizer (ASan), Git, ChatGPT, Github Desktop, and Ubuntu Terminal.
I used ChatGPT to create a timeline for my project, helping me prioritize which coding tasks to tackle first and spread the workload into manageable chunks of hours throughout the day to save time and energy. I also used ChatGPT to help me understand terminal outputs and compiler errors. ChatGPT assisted me with debugging, although I also completed a significant portion of the debugging independently. I also had a fatal error for CRLF line endings with the skill.md file which Chatgpt showed me how to fix through the unbuntu terminal. This caused the e2e file to not pass>

## 1. LRU cache: why get and put are O(1)
A get() hit on a middle node-I find n with map_.find(key). I detach it by setting n->prev->next = n->next and n->next->prev = n->prev, then clear n->prev and n->next. To make it the most recently used node, I set n->prev = nullptr, n->next = head_, head_->prev = n, and finally head_ = n. The former neighbors now point to each other, and the former head points back to n.

A put() that evicts-For a new key in a full cache with positive capacity, map_.try_emplace(key, nullptr) creates the map entry. I save victim = tail_. If the victim has a predecessor, I set victim->prev->next = nullptr. If it was the only node, I set head_ = nullptr. In both cases, I set tail_ = victim->prev, clear both links on the victim, erase its key from the map, and delete the node. For the new node, I set node->prev = nullptr and node->next = head_. If a head exists, I set head_->prev = node. Otherwise, I set tail_ = node. Finally, I set head_ = node and store the new node pointer in the new key’s map entry.
The list work touches a fixed number of nodes. Hash lookup, insertion, and erasure take constant time on average, so both operations take expected O(1) time.
## 2. Heap and top_k
I keep the k largest values seen so far in a min-heap. Once the heap is full, its root is the smallest value I would keep. I can skip a value at or below that cutoff after one comparison. For a larger value, I remove the root and insert the new value. Each heap operation costs O(log k), so processing n values takes O(n log k) for k ≥ 2. For k = 1, it takes O(n).

With 100,000 numbers and ASan enabled, top_k(10) took 12.9 ms and a full sort took 83.2 ms. Selecting ten values was about 6.4 times faster in that run. ASan adds overhead, so these timings describe the instrumented build.
## 3. BST height
Inserting 1,000 IDs in increasing order produced a tree of height 1,000. Inserting the shuffled IDs produced a height of 25. With increasing IDs, each new ID becomes the right child of the previous one. To find ID 1,000, the search visits all 1,000 nodes. Since lookup takes O(height), it takes O(n) in this case. An AVL or red-black tree would keep the height O(log n) for either insertion order.

## 4. Three colors in DFS
White means unvisited, gray means active on the current DFS path, and black means finished. An edge to a gray node closes a directed cycle because the current path already leads from that node to the one being explored.
In the diamond with edges a → b, a → c, b → d, and c → d, DFS can finish d through b before it explores c. When c reaches d, d is black, so DFS can skip it. Treating every edge to a visited node as a cycle would flag this diamond incorrectly.

## 5. Inverted index vs. linear scan
| Documents | Index (ms/query) | Linear (ms/query) | Speedup |
|----------:|-----------------:|------------------:|--------:|
|       100 |            0.087 |             0.704 |    8.1x |
|     1,000 |            0.496 |              7.20 |   14.5x |
|     5,000 |             2.34 |              37.3 |   16.0x |

The linear scan checks every document on each query. The index only needs the posting lists for the query terms. My benchmark uses six words, and each word appears in about a 1/3 of the documents. As the colelction grows, those specific lists grow too. That helps answer the question on why indexed quieres also took longer at larger sizes. A query is a rarer word and would touch a smaller fraction of that collection.

## 6. Threat model
The default command chain rejects listed shell operators and destructive command patterns, and it limits execution to programs on an allowlist. It asks for confirmation before running git, make, g++, or python3, and limits requests to five commands per 60 seconds. These checks reduce accidental command chaining, output redirection, and repeated execution. An approved interpreter can still perform file or network operations with the process’s permissions, so the confirmation step depends on the user understanding what they approve.

## 7. What I would design differently
I would use an AVL tree for the record index. Sequential IDs are a natrual insertion order for new records, and that order gave my tree a height of 1,000. Maintaining balance after insertions and removals would keep lookup O(log n) even when records arrive in ID order.