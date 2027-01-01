# Order Book

![CI](https://github.com/cyclne/orderbook/actions/workflows/ci.yml/badge.svg)

C++17 limit order book and matching engine for a single instrument: price-time-priority limit and market matching, trade log, cancel and replace by id, best bid/ask.

## Works
- Add limit orders: rest if non-crossing, match if crossing
- Price-time priority: best opposite price first, FIFO at each price level
- Partial fills; limit remainder rests at its limit price
- Trades print at the resting order's price (incoming order may get price improvement)
- Trade log with sequential trade ids (`OrderBook::trades()`)
- Reject duplicate ids, zero quantity, invalid `filled`
- Cancel by id
- Replace by id: cancel + fresh limit order, same id, new price and quantity; loses time priority, can cross (`OrderBook::replace()`)
- Market orders: sweep the opposite side at resting prices, never rest, unfilled remainder cancelled (`OrderBook::addMarket()`)
- Best bid/ask, order count

## Not implemented yet
- Depth snapshot

## Quality
- 21 unit test cases (add/cancel, matching, partial fills, FIFO, price improvement, market orders, replace)
- Full 10-order trace comparison vs `NaiveBook`, including market order id7 (6 trades, 24 qty)
- 1,000-op randomized differential test vs `NaiveBook` (341 trades, seed 42), limit + market + replace + cancel
- Invariant checker `debugCheck()` after every operation
- ASan/UBSan clean
- GitHub Actions CI: CMake build + test run

## Build and run

```bash
cmake -S . -B build -DCMAKE_BUILD_TYPE=Debug
cmake --build build
./build/v0