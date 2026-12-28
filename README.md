# Order Book v0

![CI](https://github.com/cyclne/orderbook/actions/workflows/ci.yml/badge.svg)

C++17 limit order book for a single instrument: resting limit orders, cancel by id, and best bid/ask.

## Works
- Add non-crossing buy/sell limit orders
- Reject duplicate ids, zero quantity, crossing limits
- Cancel by id; FIFO within a price level
- Best bid/ask

## Not implemented yet
- Matching: crossing limits are rejected by design in v0
- Market orders, partial fills, replace

## Quality
- 10 unit tests
- Trace-subset comparison between `OrderBook` and `NaiveBook`
- 1,000-op randomized differential test vs `NaiveBook` (seed 42)
- Invariant checker `debugCheck()` after every operation
- ASan/UBSan clean
- GitHub Actions CI: CMake build + test run

## Build and run

```bash
cmake -S . -B build -DCMAKE_BUILD_TYPE=Debug
cmake --build build
./build/v0
```

Or directly:

```bash
c++ -std=c++17 -Wall -Wextra -Wpedantic \
  -fsanitize=address,undefined -g v0.cpp -o v0
./v0
```

## Design
- `std::map` price levels: bids high to low, asks low to high, so `begin()` is always the best price.
- `std::list` per level for FIFO time priority; iterators stay valid across insertions and erases.
- `std::unordered_map` maps each order id to its price, side, and list iterator for fast cancel.
- `NaiveBook` (a vector with linear scans) is deliberately simple and slow; it is the independent reference model for differential testing.

## Complexity (v0, no matching)
Let `N` be resting orders and `L` price levels.
- `addLimit`: `O(log L)` to find/create the level, plus `O(1)` average lookup insert.
- `cancel`: `O(1)` average lookup, `O(log L)` to find/erase the level, `O(1)` list erase.
- `bestBid` / `bestAsk`: `O(1)`.
- `frontOrder`: `O(log L)`.
- Memory: `O(N + L)`.

## Design tradeoffs
- Ordered maps make best-price access and ordered printing trivial at the cost of tree allocations.
- Per-level `std::list` gives stable iterators and `O(1)` removal from the middle; lookup stores iterators directly.
- `unordered_map` gives average `O(1)` id lookup; worst-case hashing is not a concern at this scale.
- `NaiveBook` is not optimized on purpose: an independent, obviously-correct reference catches bugs the real data structures hide.

## Paper trace
- [Orders](docs/paper-trace-orders.jpg)
- [Worked matching trace](docs/paper-trace-walkthrough.jpg) — target behavior for module 3; v0 rejects crossing limits by design.
