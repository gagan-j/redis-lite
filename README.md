# RedisLite

A high-performance in-memory key-value store built from scratch in C++. RedisLite implements RESP-style command parsing, a thread pool–based concurrency model, LRU eviction, TTL-based key expiry, and AOF persistence.

> Built to understand what happens *under the hood* of production caching systems.

---

## Features

- **RESP Protocol** — Wire-compatible with `redis-cli`; parses inbound RESP-formatted commands
- **Thread Pool** — Fixed-size worker pool dispatches client connections concurrently, avoiding per-connection thread overhead
- **LRU Eviction** — O(1) eviction using a doubly-linked list + hash map; configurable capacity
- **TTL / Key Expiry** — Background thread with a min-heap wakes precisely at next expiry, no polling
- **AOF Persistence** — Append-only file logs every write; replays on startup to restore state
- **Mutex-guarded Store** — Fine-grained locking on the hash map and LRU cache independently

---

## Architecture

```
Client (redis-cli / custom)
        │  TCP / RESP
        ▼
  ┌─────────────┐
  │   Server    │  accept() loop on port 6379
  └──────┬──────┘
         │ enqueue(fd)
  ┌──────▼──────┐
  │ Thread Pool │  4 worker threads
  └──────┬──────┘
         │ handle_client(fd)
  ┌──────▼──────────────────────────┐
  │         Command Pipeline        │
  │  parse_resp → handle_cmd        │
  │       │              │          │
  │  resp_parser     command_handler│
  └───────┬──────────────┬──────────┘
          │              │
    ┌─────▼──────┐  ┌────▼──────────┐
    │  database  │  │   lru_cache   │
    │ (hash map) │  │ (list + map)  │
    └─────┬──────┘  └───────────────┘
          │
    ┌─────▼──────┐
    │persistence │  appendonly.aof
    └────────────┘
```

### Component Breakdown

| Component | File | Responsibility |
|---|---|---|
| TCP Server | `server.cpp` | Socket setup, accept loop, thread pool dispatch |
| Thread Pool | `thread_pool.cpp` | Worker threads, task queue, condition variable signaling |
| RESP Parser | `resp_parser.cpp` | Deserializes Redis wire protocol into `vector<string>` |
| Command Handler | `command_handler.cpp` | Routes SET / GET / DEL / EXPIRE to database layer |
| Database | `database.cpp` | `unordered_map` store, expiry heap, mutex-guarded access |
| LRU Cache | `lru_cache.cpp` | Doubly-linked list + hash map, O(1) put/get/evict |
| Persistence | `persistence.cpp` | AOF write (append) and read (replay on boot) |

---

## Supported Commands

| Command | Syntax | Description |
|---|---|---|
| `SET` | `SET key value` | Store a key-value pair |
| `GET` | `GET key` | Retrieve value by key |
| `DEL` | `DEL key` | Delete a key |
| `EXPIRE` | `EXPIRE key seconds` | Set TTL on an existing key |

---

## Build & Run

**Prerequisites:** GCC/Clang with C++17 support, CMake ≥ 3.15

```bash
git clone https://github.com/gagan-j/redis-lite.git
cd redis-lite

mkdir build && cd build
cmake ..
make

./redis_lite
# Server listening on port 6379
```

**Connect with redis-cli:**

```bash
redis-cli -p 6379

127.0.0.1:6379> SET name "Alice"
OK
127.0.0.1:6379> GET name
"Alice"
127.0.0.1:6379> EXPIRE name 10
OK
127.0.0.1:6379> GET name     # after 10s
(nil)
```

---

## Performance

Benchmarked under concurrent mixed read/write workloads using a custom multi-threaded C++ benchmark client.

### Throughput vs. Concurrency

| Threads | QPS | Avg Latency (ms) | p50 (ms) | p95 (ms) | p99 (ms) |
|---------|-----|-----------------|----------|----------|----------|
| 1 | 33,132 | 0.028 | 0.036 | 0.042 | 0.047 |
| 2 | 37,254 | 0.050 | 0.039 | 0.071 | 0.154 |
| 5 | 58,955 | 0.059 | 0.038 | 0.106 | 0.141 |
| 10 | 59,172 | 0.102 | 0.043 | 0.122 | 0.210 |
| 20 | 68,933 | 0.141 | 0.046 | 0.115 | 0.158 |
| 50 | 68,875 | 0.269 | 0.044 | 0.114 | 0.151 |

![Performance Scaling](./benchmark_graph.png)

### Key Observations

- **~2× throughput gain** scaling from 1 → 20 threads (33K → 69K QPS), showing effective parallelism from the thread pool
- **p50 latency stays under 0.05 ms** across all concurrency levels — the common case remains fast even under heavy load
- **Throughput plateaus at 20 threads**, consistent with the 4-worker pool reaching saturation; additional threads contend on the accept queue rather than adding capacity
- **p99 spike at 10 threads** reflects mutex contention on the shared hash map before the thread pool becomes the bottleneck; stabilizes at higher concurrency
- **Max latency grows linearly** with thread count (0.13 ms → 0.8 ms at 50 threads) — expected tail behavior from queuing under saturation

---

## Design Decisions

**Why a fixed thread pool instead of one-thread-per-connection?**  
Unbounded thread creation degrades under high connection volume due to context-switch overhead and stack memory. A fixed pool bounds resource usage and keeps scheduling predictable.

**Why a min-heap for TTL expiry?**  
A background polling loop wastes CPU checking keys that haven't expired. The min-heap lets the cleaner thread sleep until *exactly* the next expiry time using `condition_variable::wait_until`, giving O(log n) scheduling with no busy-waiting.

**Why a doubly-linked list + hash map for LRU?**  
Both `lru_get` and `lru_put` need O(1) access and O(1) reordering. The hash map gives pointer lookup; the linked list gives O(1) move-to-front and tail eviction. Standard LRU textbook implementation with real eviction wired to `del_key`.

**Why AOF over snapshots?**  
AOF has lower recovery risk — every write is durable. Snapshots can lose data between forks. For a small server, the append overhead is negligible.

---

## Project Structure

```
redis-lite/
├── CMakeLists.txt
├── .gitignore
├── benchmark.cpp
├── benchmark_graph.png
├── benchmark_summary.csv
├── plot_benchmarks.py
├── include/
│   ├── command_handler.h
│   ├── database.h
│   ├── handle_client.h
│   ├── lru_cache.h
│   ├── persistence.h
│   ├── resp_parser.h
│   ├── server.h
│   └── thread_pool.h
└── src/
    ├── command_handler.cpp
    ├── database.cpp
    ├── handle_client.cpp
    ├── lru_cache.cpp
    ├── main.cpp
    ├── persistence.cpp
    ├── resp_parser.cpp
    ├── server.cpp
    └── thread_pool.cpp
```

---

## License

MIT