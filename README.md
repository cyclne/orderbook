# Order Book v0

C++17 limit order book: resting limit orders, cancel by id, best bid/ask.

## Works
- Add non-crossing buy/sell limit orders
- Reject duplicate ids, zero quantity, crossing limits
- Cancel by id; FIFO within a price level
- Best bid/ask; 10 tests

## Not implemented yet
- Matching: crossing limits are rejected by design in v0
- Market orders, partial fills, replace

## Build
c++ -std=c++17 -Wall -Wextra -Wpedantic -fsanitize=address,undefined -g v0.cpp -o v0
./v0

## Design
- `std::map` price levels: bids high→low, asks low→high
- `std::list` per level for FIFO
- `std::unordered_map` id → list iterator for O(1) cancel