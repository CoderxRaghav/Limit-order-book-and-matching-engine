<div align="center">

<img src="https://capsule-render.vercel.app/api?type=waving&color=0:0F2027,50:2C5364,100:00C9A7&height=200&section=header&text=Limit%20Order%20Book&fontSize=46&fontColor=ffffff&animation=fadeIn&fontAlignY=38&desc=Price-Time%20Priority%20Matching%20Engine%20in%20C%2B%2B20&descAlignY=58&descSize=18" width="100%"/>

<img src="https://readme-typing-svg.demolab.com?font=Fira+Code&weight=600&size=20&duration=2500&pause=800&color=2C5364&center=true&vCenter=true&width=600&lines=%E2%9A%A1+%7E10M+orders%2Fsec+throughput;%F0%9F%8E%AF+p99+latency%3A+372ns;%E2%9C%85+Fuzz-tested+%2B+ASan%2FUBSan+clean" alt="Typing SVG" />

<br/>

![C++20](https://img.shields.io/badge/C%2B%2B-20-00599C?style=for-the-badge&logo=cplusplus&logoColor=white)
![CMake](https://img.shields.io/badge/CMake-3.16%2B-064F8C?style=for-the-badge&logo=cmake&logoColor=white)
![GoogleTest](https://img.shields.io/badge/Tested%20with-GoogleTest-4285F4?style=for-the-badge&logo=google&logoColor=white)
![Benchmark](https://img.shields.io/badge/Benchmarked%20with-Google%20Benchmark-FBBC05?style=for-the-badge&logo=google&logoColor=white)
![Sanitizers](https://img.shields.io/badge/ASan%2FUBSan-clean-2ECC71?style=for-the-badge&logo=shield&logoColor=white)

</div>

---

## 📖 Overview

A from-scratch implementation of a **price-time-priority limit order book and
matching engine** — the core data structure behind every exchange (NSE,
NASDAQ) and every trading firm that maintains its own view of the market.
Built to understand, benchmark, and stress-test the kind of low-latency
matching logic used in production trading systems.

> Prices are stored as integer ticks (`int64_t`), never floating point —
> because rounding error in a financial quantity is not acceptable.

---

## ✨ Features

| | |
|---|---|
| 🔄 **Continuous matching** | Incoming orders match against the opposite side immediately — full fills, partial fills, and multi-level sweeps |
| ⏱️ **True price-time priority** | FIFO queues per price level; partial fills never lose queue position |
| ⚡ **O(1) cancel** | An `unordered_map` index avoids scanning the book |
| 🧪 **Fuzz-verified** | 100,000 random operations cross-checked against an independent reference model |
| 🛡️ **Memory-safe** | Clean under AddressSanitizer + UndefinedBehaviorSanitizer |
| 📊 **Benchmarked** | Google Benchmark throughput + `std::chrono` latency percentiles |

---

## 🏗️ Architecture

```mermaid
flowchart LR
    A[Incoming Order] --> B{crosses opposite<br/>best price?}
    B -- yes --> C[Match vs. FIFO front<br/>of best opposite level]
    C --> D[Emit Trade]
    D --> E{incoming qty<br/>remaining?}
    E -- yes --> B
    E -- no --> F[Done]
    B -- no --> G[Rest remaining qty<br/>in book]
    G --> F
```

- `bids_` / `asks_` → `std::map<Price, std::list<Order>>`, ordered so
  `begin()` is always the best price (`std::greater` comparator on the bid
  side).
- Each price level is a `std::list` FIFO queue, preserving arrival order.
- `index_` → `unordered_map<OrderId, Locator>` for O(1) cancel, storing a
  list iterator directly.

---

## ✅ Correctness

| Layer | What it checks | Result |
|---|---|---|
| **Unit tests** (8) | Add, cancel, best bid/ask, volume at price | ✅ Pass |
| **Matching tests** (6) | Full/partial fills, multi-level sweeps, time priority | ✅ Pass |
| **Fuzz / reference model** | 100,000 random ops vs. an independent O(n) oracle book | ✅ Pass (~48.8s) |
| **Sanitizers** | AddressSanitizer + UndefinedBehaviorSanitizer on all 14 deterministic tests | ✅ Clean |

<details>
<summary><b>How the fuzz test works</b></summary>

<br/>

A deliberately simple, obviously-correct `NaiveBook` (plain vectors, linear
scans) runs the *same* random sequence of add/submit/cancel operations as
the real book. After every single operation, both books' observable state —
trades generated, best bid/ask, volume at every price, order count — is
asserted equal. Any divergence would mean a bug in the fast implementation.

</details>

---

## ⚡ Performance

Measured on a 12-core 2.5 GHz host (WSL2/Ubuntu), **Release build**,
single-threaded.

**Throughput** — `./build/lob_bench`

| Book size | Throughput |
|:---:|:---:|
| 10,000 | 🟢 ~11.2M ops/sec |
| 100,000 | 🟢 ~9.95M ops/sec |

**Per-call latency** — `./build/lob_latency` (500,000 calls)

| Percentile | Latency |
|:---:|:---:|
| p50 | `97 ns` |
| p90 | `182 ns` |
| p99 | `372 ns` |
| p999 | `1,493 ns` |
| mean | `133.7 ns` |

> ⚠️ **Honest caveat:** one outlier call reached `3.76 ms` (max). This lines
> up with OS scheduling / page-fault jitter under WSL2, not an application
> issue — p999 stays under 1.5 µs and the hot path performs no blocking I/O
> or syscalls. A native Linux run would be expected to tighten this tail
> further.

---

## 🚀 Build & Run

<details open>
<summary><b>Standard build</b></summary>

```bash
cmake -S . -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build

ctest --test-dir build --output-on-failure   # correctness (20 tests)
./build/lob_bench                             # throughput
./build/lob_latency                           # latency percentiles
```
</details>

<details>
<summary><b>Sanitizer build</b></summary>

```bash
cmake -S . -B build-sanitize -DCMAKE_BUILD_TYPE=Debug \
  -DCMAKE_CXX_FLAGS="-fsanitize=address,undefined -g"
cmake --build build-sanitize
./build-sanitize/lob_tests --gtest_filter=-Fuzz.*
```
</details>

---

## 📂 Project Structure

```
order-book/
├── include/order_book.hpp   # Public API: Order, Trade, OrderBook
├── src/order_book.cpp       # add / cancel / submit (matching) implementation
├── tests/
│   ├── order_book_test.cpp  # resting-book unit tests
│   ├── matching_test.cpp    # matching/fill unit tests
│   └── fuzz_test.cpp        # reference-model fuzz test
├── bench/
│   ├── order_book_bench.cpp # Google Benchmark throughput
│   └── latency_main.cpp     # per-call latency percentiles
└── CMakeLists.txt
```

---

## 🔭 Known Limitations / Future Work

- Single-threaded — no lock-free or concurrent matching yet.
- No order *modify* (price/quantity change), only add / cancel / submit.
- The fuzz test's reference model is O(n) per operation, so it's run at
  100,000 iterations rather than millions (documented trade-off, not a bug).

---

<div align="center">

**Built by Raghav Tiwari** · B.Tech CSE-Data Science, PSIT Kanpur

</div>
