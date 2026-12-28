# Order Book v0

![CI](https://github.com/cyclne/orderbook/actions/workflows/ci.yml/badge.svg)

C++17 limit order book: resting limit orders, cancel by id, best bid/ask.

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