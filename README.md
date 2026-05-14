# Market Anomalies Handler

A C++20 low-latency market data feed handler prototype that maintains a **consistent internal market state** even when the exchange feed itself is temporarily inconsistent.

This project handles:

- Crossed markets (`best_bid > best_ask`)
- Locked books (`best_bid == best_ask`)
- Auction states
- Halt states
- Quotes during halts
- Venue-specific state codes
- Sequence gaps
- Snapshot recovery
- Incremental resynchronization
- Raw vs normalized publishing
- Deterministic replay scenarios

The design goal is simple:

> Preserve exchange truth while protecting downstream systems from consuming unsafe market state.

---

# Why This Exists

Most toy feed handlers do this:

```cpp
onBookUpdate(...)
{
    updateBook();
    publishBestBidOffer();
}
```

That works until reality arrives.

Real exchanges are messy.

Feeds can temporarily produce:

- crossed books
- locked books
- auction-only phases
- volatility pauses
- sequence gaps
- stale updates
- quotes during halts
- inconsistent incremental updates
- packet loss
- exchange-specific weird behavior

Example:

```text
best_bid=101.25
best_ask=101.24
phase=ContinuousTrading
```

Naive system:

```text
publish crossed BBO
strategy trades
bad things happen
```

Correct system:

```text
CrossedBook=true
ExecutableBBO=suppressed
RecoveryMode=possible
RawState=preserved
```

That is the philosophy of this project.

The engine does not attempt to "repair" exchange truth.

It preserves raw state and derives a safer downstream view.

---

# Core Design Principle

The most important idea in the project:

Raw exchange state and executable market state are NOT the same thing.

The system therefore maintains two layers.

---

# Layer 1 — Raw Exchange State

This stores exactly what the exchange feed currently implies.

Examples:

```text
raw best bid
raw best ask
raw halt status
raw auction state
raw imbalance
raw indicative price
raw venue phase code
raw crossed/locked state
```

This layer never lies.

It never modifies prices.

It never repairs books.

---

# Layer 2 — Normalized Internal State

This is what downstream systems consume.

Examples:

```text
is_executable
quote usability
normalized phase
suppressed BBO
anomaly flags
recovery state
```

Example:

Raw feed:

```text
best_bid=101.25
best_ask=101.24
phase=ContinuousTrading
```

Internal view:

```text
CrossedBook=true
ExecutableBBO=none
quote_usability=None
```

---

# Architecture

```text
Replay Harness / Feed Input
            |
            v
Venue Policy Adapter
            |
            v
Instrument State Engine
      |
      |---- Order Book Core
      |
      |---- Trading Phase State
      |
      |---- Auction Tracker
      |
      |---- Anomaly Detector
      |
      |---- Recovery Controller
      |
      |---- Snapshot Handler
      |
      |---- State Deriver
            |
            |
            +------ Raw Publisher Ring
            |
            +------ Normalized Publisher Ring
```

The Instrument State Engine owns the complete market state of an instrument.

Not just the book.

---

# Directory Layout

```text
market_anomalies_handler/
├── CMakeLists.txt
├── include/
│   ├── anomaly_event.hpp
│   ├── instrument_state_engine.hpp
│   ├── messages.hpp
│   ├── order_book.hpp
│   ├── publisher.hpp
│   ├── recovery.hpp
│   ├── replay_harness.hpp
│   ├── types.hpp
│   └── venue_policy.hpp
│
└── src/
    ├── instrument_state_engine.cpp
    ├── main.cpp
    ├── order_book.cpp
    ├── replay_harness.cpp
    └── venue_policy.cpp
```

---

# Phase 1 Features

Initial implementation supported:

### Market anomalies

- crossed books
- locked books
- halt state
- quotes during halt
- unknown phase + quotes
- auction state handling

### Trading phase normalization

```cpp
enum class TradingPhase
{
    Unknown,
    PreOpen,
    OpeningAuction,
    AuctionCall,
    ContinuousTrading,
    VolatilityAuction,
    IntradayAuction,
    ClosingAuction,
    Halted,
    Paused,
    PostClose,
    Closed
};
```

### Quote usability model

```cpp
enum class QuoteUsability
{
    None,
    IndicativeOnly,
    FirmNonExecutable,
    FirmExecutable
};
```

### Venue policy abstraction

```cpp
EquitiesVenuePolicy
CryptoVenuePolicy
```

### Raw vs executable BBO separation

---

# Phase 2 Additions

Phase 2 extends the project toward more production-like feed handling.

Main additions:

- snapshot recovery
- sequence gap detection
- sequence-aware resynchronization
- snapshot application
- recovery controller
- raw vs normalized ring buffers
- deterministic replay framework

---

# Sequence Gap Detection

Incremental feeds rely on sequencing.

Example:

```text
1
2
3
5
```

Message:

```text
seq=4
```

never arrived.

That means:

```text
local book may be corrupted
```

We cannot safely continue.

The system enters:

```text
RecoveryMode
```

and requests a snapshot.

---

# Recovery Flow

```text
incremental feed
      |
      |
      v

1
2
3
5

      |
      |
      v

SequenceGap detected

      |
      |
      v

RecoveryMode=true

      |
      |
      v

SnapshotRequested

      |
      |
      v

snapshot arrives

      |
      |
      v

SnapshotApplied

      |
      |
      v

resume incremental updates
```

---

# Recovery Controller

Recovery state machine:

```cpp
enum class RecoveryState
{
    Healthy,
    GapDetected,
    SnapshotRequested,
    SnapshotApplied,
    Recovered
};
```

Tracked state:

```cpp
expected_next_seqno
last_received_seqno
last_applied_snapshot_seqno
needs_snapshot
```

This prevents trading on corrupted local books.

---

# Snapshot Messages

Snapshot messages rebuild book state.

```cpp
struct SnapshotMessage
{
    InstrumentId instrument_id;

    std::vector<SnapshotLevel> levels;

    uint64_t snapshot_seqno;

    uint64_t event_nanos;
};
```

Applying a snapshot:

```text
clear book
rebuild price levels
reset sequence state
clear recovery mode
resume processing
```

---

# Raw Publisher Ring

Raw publisher stores feed-side events.

Example:

```cpp
struct RawMarketEvent
{
    InstrumentId instrument_id;

    RawEventType type;

    uint64_t seqno;

    uint64_t event_nanos;

    uint32_t flags;
};
```

Example events:

```text
BookUpdate
PhaseUpdate
AuctionUpdate
SnapshotRequested
SnapshotApplied
HaltUpdate
```

Useful for:

- replay
- diagnostics
- auditing
- debugging
- feed quality analysis

---

# Normalized Publisher Ring

Normalized output publishes downstream-safe views.

```cpp
struct NormalizedMarketView
{
    InstrumentId instrument_id;

    TradingPhase phase;

    QuoteUsability usability;

    optional BBO

    optional auction values

    anomaly flags

    bool executable;

    bool recovering;
};
```

Key idea:

Raw output shows:

```text
what happened
```

Normalized output shows:

```text
what downstream systems should trust
```

---

# Anomaly Flags

```cpp
enum class MarketAnomaly
{
    None                =0,

    LockedBook          =1<<0,

    CrossedBook         =1<<1,

    HaltButQuotesFlow   =1<<2,

    QuotesWithoutState  =1<<3,

    InvalidAuctionData  =1<<4,

    StaleBook           =1<<5,

    RecoveryMode        =1<<6,

    SequenceGap         =1<<7,

    SnapshotApplied     =1<<8,

    SnapshotRequested   =1<<9
};
```

A market can have multiple flags simultaneously.

Example:

```text
RecoveryMode
SequenceGap
SnapshotRequested
```

---

# Trading Phase State

Trading phase is intentionally richer than:

```text
OPEN/CLOSED
```

Supported:

```text
PreOpen

OpeningAuction

AuctionCall

ContinuousTrading

VolatilityAuction

IntradayAuction

ClosingAuction

Paused

Halted

PostClose

Closed
```

---

# Venue Policy Layer

Exchange-specific logic lives here.

```cpp
class VenuePolicy
{
public:

virtual TradingPhase
normalize_phase_from_exchange_code(
uint32_t code)=0;

virtual bool
allow_locked_book_in_phase(
TradingPhase)=0;

virtual bool
allow_crossed_book_in_phase(
TradingPhase)=0;

virtual bool
quotes_executable_in_phase(
TradingPhase)=0;

};
```

Implemented:

```text
equities
crypto
```

This prevents exchange-specific behavior from leaking into book logic.

---

# Current Replay Scenarios

Current deterministic scenarios:

### Scenario 1

```text
gap
-> snapshot request
-> snapshot application
-> healthy recovery
```

### Scenario 2

```text
auction state
+
crossed market
```

### Scenario 3

```text
halt
+
quotes continue
```

---

# Build

```bash
cmake -S . -B build -DCMAKE_BUILD_TYPE=Release

cmake --build build -j
```

---

# Run

Default:

```bash
./build/market_anomalies_handler
```

Equities:

```bash
./build/market_anomalies_handler equities
```

Crypto:

```bash
./build/market_anomalies_handler crypto
```

---

# Test Commands

Search for recovery:

```bash
./build/market_anomalies_handler equities | grep RecoveryMode
```

Search snapshot flow:

```bash
./build/market_anomalies_handler equities | grep Snapshot
```

Search crossed books:

```bash
./build/market_anomalies_handler equities | grep CrossedBook
```

Search halts:

```bash
./build/market_anomalies_handler equities | grep HaltButQuotesFlow
```

Save outputs:

```bash
./build/market_anomalies_handler equities > equities.txt

./build/market_anomalies_handler crypto > crypto.txt
```

Compare:

```bash
diff -u equities.txt crypto.txt
```

---

# Example Output

```text
SCENARIO:

gap
->
snapshot
->
healthy book

RAW
instrument=101
seq=5
type=SnapshotRequested
flags=RecoveryMode|SequenceGap|SnapshotRequested

NORMALIZED
instrument=101
recovering=true
executable=false
bbo=suppressed

RAW
instrument=101
type=SnapshotApplied

NORMALIZED
instrument=101
recovering=false
executable=true
bbo=(10001@700 / 10007@600)
```

This demonstrates:

1. sequence gap detected

2. recovery entered

3. executable book suppressed

4. snapshot applied

5. market restored

---

# Example Output — Halt State

```text
phase=Halted

usability=FirmNonExecutable

flags=HaltButQuotesFlow

executable=false
```

Quotes may still exist internally.

But downstream should not trade.

---

# Example Output — Auction Cross

```text
phase=OpeningAuction

CrossedBook=true

quote_usability=IndicativeOnly

ExecutableBBO=suppressed
```

Auction pricing and executable trading are different concepts.

---

# Hot Path Design

Cheap operations:

```text
update level

compute BBO

set flags

derive usability
```

Avoid:

```text
heap allocations

strings

logging

complex repair logic
```

Heavy diagnostics should live off hot path.

---

# Current Limitations

Current implementation intentionally favors readability.

Not yet included:

- live sockets
- binary decoders
- multicast
- FIX/ITCH/SBE parsers
- snapshot fetch threads
- real sequence buffering
- lock-free queues
- real exchange integration
- cache-optimized ladders

---

# Production Improvements

Future upgrades:

### replace std::map

Possible structures:

```text
flat ladders

indexed books

cache-friendly arrays

intrusive containers
```

### add real recovery

```text
detect gap

request exchange snapshot

buffer incrementals

apply snapshot

replay buffer
```

### lock-free queues

Replace ring implementation with:

```text
SPSC queues

MPSC queues

cache-line alignment
```

### metrics

Track:

```text
cross counts

lock counts

gap counts

snapshot latency

recovery duration
```

---

# Final Summary

This project builds a market-state engine rather than a simple order-book updater.

The handler:

preserves exchange truth

detects anomalies

normalizes state

handles recovery

suppresses unsafe executable quotes

publishes both raw and downstream-safe views

and maintains deterministic behavior under anomalous market conditions.

# Output Log
```bash
trading/market_feed_handler/market_anomalies_handler 4s ➜ ./build/market_anomalies_handler
market_anomalies_handler
venue_policy=equities

============================================================
SCENARIO: gap -> recovery -> snapshot -> healthy continuous book
============================================================
RAW        instrument=101 seq=1 type=PhaseUpdate flags=None
NORMALIZED instrument=101 seq=1 phase=ContinuousTrading usability=FirmExecutable executable=false recovering=false flags=None bbo=(suppressed)

RAW        instrument=101 seq=2 type=BookUpdate flags=None
NORMALIZED instrument=101 seq=2 phase=ContinuousTrading usability=FirmExecutable executable=false recovering=false flags=None bbo=(suppressed)

RAW        instrument=101 seq=3 type=BookUpdate flags=None
NORMALIZED instrument=101 seq=3 phase=ContinuousTrading usability=FirmExecutable executable=true recovering=false flags=None bbo=(10000@500 / 10005@400)

RAW        instrument=101 seq=5 type=SnapshotRequested flags=RecoveryMode|SequenceGap|SnapshotRequested
RAW        instrument=101 seq=5 type=BookUpdate flags=RecoveryMode|SequenceGap|SnapshotRequested
NORMALIZED instrument=101 seq=5 phase=ContinuousTrading usability=FirmExecutable executable=false recovering=true flags=RecoveryMode|SequenceGap|SnapshotRequested bbo=(suppressed)

RAW        instrument=101 seq=5 type=SnapshotApplied flags=SnapshotApplied
NORMALIZED instrument=101 seq=5 phase=ContinuousTrading usability=FirmExecutable executable=true recovering=false flags=None bbo=(10001@700 / 10007@600)

RAW        instrument=101 seq=6 type=BookUpdate flags=None
NORMALIZED instrument=101 seq=6 phase=ContinuousTrading usability=FirmExecutable executable=true recovering=false flags=None bbo=(10002@800 / 10007@600)

============================================================
SCENARIO: auction state tolerates locked/crossed raw book but suppresses executable view
============================================================
RAW        instrument=202 seq=1 type=PhaseUpdate flags=None
NORMALIZED instrument=202 seq=1 phase=OpeningAuction usability=FirmNonExecutable executable=false recovering=false flags=None bbo=(suppressed)

RAW        instrument=202 seq=2 type=AuctionUpdate flags=None
NORMALIZED instrument=202 seq=2 phase=OpeningAuction usability=IndicativeOnly executable=false recovering=false flags=None bbo=(suppressed) indicative=25000 imbalance=10000

RAW        instrument=202 seq=3 type=BookUpdate flags=None
NORMALIZED instrument=202 seq=3 phase=OpeningAuction usability=IndicativeOnly executable=false recovering=false flags=None bbo=(suppressed) indicative=25000 imbalance=10000

RAW        instrument=202 seq=4 type=BookUpdate flags=None
NORMALIZED instrument=202 seq=4 phase=OpeningAuction usability=IndicativeOnly executable=false recovering=false flags=CrossedBook bbo=(suppressed) indicative=25000 imbalance=10000

============================================================
SCENARIO: halt state while quote updates continue
============================================================
RAW        instrument=303 seq=1 type=PhaseUpdate flags=None
NORMALIZED instrument=303 seq=1 phase=ContinuousTrading usability=FirmExecutable executable=false recovering=false flags=None bbo=(suppressed)

RAW        instrument=303 seq=2 type=BookUpdate flags=None
NORMALIZED instrument=303 seq=2 phase=ContinuousTrading usability=FirmExecutable executable=false recovering=false flags=None bbo=(suppressed)

RAW        instrument=303 seq=3 type=BookUpdate flags=None
NORMALIZED instrument=303 seq=3 phase=ContinuousTrading usability=FirmExecutable executable=true recovering=false flags=None bbo=(5000@1200 / 5005@1100)

RAW        instrument=303 seq=4 type=HaltUpdate flags=None
NORMALIZED instrument=303 seq=4 phase=Halted usability=FirmNonExecutable executable=false recovering=false flags=HaltButQuotesFlow bbo=(suppressed)

RAW        instrument=303 seq=5 type=BookUpdate flags=HaltButQuotesFlow
NORMALIZED instrument=303 seq=5 phase=Halted usability=FirmNonExecutable executable=false recovering=false flags=HaltButQuotesFlow bbo=(suppressed)


trading/market_feed_handler/market_anomalies_handler ➜ ./build/market_anomalies_handler equities
market_anomalies_handler
venue_policy=equities

============================================================
SCENARIO: gap -> recovery -> snapshot -> healthy continuous book
============================================================
RAW        instrument=101 seq=1 type=PhaseUpdate flags=None
NORMALIZED instrument=101 seq=1 phase=ContinuousTrading usability=FirmExecutable executable=false recovering=false flags=None bbo=(suppressed)

RAW        instrument=101 seq=2 type=BookUpdate flags=None
NORMALIZED instrument=101 seq=2 phase=ContinuousTrading usability=FirmExecutable executable=false recovering=false flags=None bbo=(suppressed)

RAW        instrument=101 seq=3 type=BookUpdate flags=None
NORMALIZED instrument=101 seq=3 phase=ContinuousTrading usability=FirmExecutable executable=true recovering=false flags=None bbo=(10000@500 / 10005@400)

RAW        instrument=101 seq=5 type=SnapshotRequested flags=RecoveryMode|SequenceGap|SnapshotRequested
RAW        instrument=101 seq=5 type=BookUpdate flags=RecoveryMode|SequenceGap|SnapshotRequested
NORMALIZED instrument=101 seq=5 phase=ContinuousTrading usability=FirmExecutable executable=false recovering=true flags=RecoveryMode|SequenceGap|SnapshotRequested bbo=(suppressed)

RAW        instrument=101 seq=5 type=SnapshotApplied flags=SnapshotApplied
NORMALIZED instrument=101 seq=5 phase=ContinuousTrading usability=FirmExecutable executable=true recovering=false flags=None bbo=(10001@700 / 10007@600)

RAW        instrument=101 seq=6 type=BookUpdate flags=None
NORMALIZED instrument=101 seq=6 phase=ContinuousTrading usability=FirmExecutable executable=true recovering=false flags=None bbo=(10002@800 / 10007@600)

============================================================
SCENARIO: auction state tolerates locked/crossed raw book but suppresses executable view
============================================================
RAW        instrument=202 seq=1 type=PhaseUpdate flags=None
NORMALIZED instrument=202 seq=1 phase=OpeningAuction usability=FirmNonExecutable executable=false recovering=false flags=None bbo=(suppressed)

RAW        instrument=202 seq=2 type=AuctionUpdate flags=None
NORMALIZED instrument=202 seq=2 phase=OpeningAuction usability=IndicativeOnly executable=false recovering=false flags=None bbo=(suppressed) indicative=25000 imbalance=10000

RAW        instrument=202 seq=3 type=BookUpdate flags=None
NORMALIZED instrument=202 seq=3 phase=OpeningAuction usability=IndicativeOnly executable=false recovering=false flags=None bbo=(suppressed) indicative=25000 imbalance=10000

RAW        instrument=202 seq=4 type=BookUpdate flags=None
NORMALIZED instrument=202 seq=4 phase=OpeningAuction usability=IndicativeOnly executable=false recovering=false flags=CrossedBook bbo=(suppressed) indicative=25000 imbalance=10000

============================================================
SCENARIO: halt state while quote updates continue
============================================================
RAW        instrument=303 seq=1 type=PhaseUpdate flags=None
NORMALIZED instrument=303 seq=1 phase=ContinuousTrading usability=FirmExecutable executable=false recovering=false flags=None bbo=(suppressed)

RAW        instrument=303 seq=2 type=BookUpdate flags=None
NORMALIZED instrument=303 seq=2 phase=ContinuousTrading usability=FirmExecutable executable=false recovering=false flags=None bbo=(suppressed)

RAW        instrument=303 seq=3 type=BookUpdate flags=None
NORMALIZED instrument=303 seq=3 phase=ContinuousTrading usability=FirmExecutable executable=true recovering=false flags=None bbo=(5000@1200 / 5005@1100)

RAW        instrument=303 seq=4 type=HaltUpdate flags=None
NORMALIZED instrument=303 seq=4 phase=Halted usability=FirmNonExecutable executable=false recovering=false flags=HaltButQuotesFlow bbo=(suppressed)

RAW        instrument=303 seq=5 type=BookUpdate flags=HaltButQuotesFlow
NORMALIZED instrument=303 seq=5 phase=Halted usability=FirmNonExecutable executable=false recovering=false flags=HaltButQuotesFlow bbo=(suppressed)


trading/market_feed_handler/market_anomalies_handler ➜ ./build/market_anomalies_handler crypto
market_anomalies_handler
venue_policy=crypto

============================================================
SCENARIO: gap -> recovery -> snapshot -> healthy continuous book
============================================================
RAW        instrument=101 seq=1 type=PhaseUpdate flags=None
NORMALIZED instrument=101 seq=1 phase=Paused usability=FirmNonExecutable executable=false recovering=false flags=None bbo=(suppressed)

RAW        instrument=101 seq=2 type=BookUpdate flags=None
NORMALIZED instrument=101 seq=2 phase=Paused usability=FirmNonExecutable executable=false recovering=false flags=None bbo=(suppressed)

RAW        instrument=101 seq=3 type=BookUpdate flags=None
NORMALIZED instrument=101 seq=3 phase=Paused usability=FirmNonExecutable executable=false recovering=false flags=None bbo=(suppressed)

RAW        instrument=101 seq=5 type=SnapshotRequested flags=RecoveryMode|SequenceGap|SnapshotRequested
RAW        instrument=101 seq=5 type=BookUpdate flags=RecoveryMode|SequenceGap|SnapshotRequested
NORMALIZED instrument=101 seq=5 phase=Paused usability=FirmNonExecutable executable=false recovering=true flags=RecoveryMode|SequenceGap|SnapshotRequested bbo=(suppressed)

RAW        instrument=101 seq=5 type=SnapshotApplied flags=SnapshotApplied
NORMALIZED instrument=101 seq=5 phase=Paused usability=FirmNonExecutable executable=false recovering=false flags=None bbo=(suppressed)

RAW        instrument=101 seq=6 type=BookUpdate flags=None
NORMALIZED instrument=101 seq=6 phase=Paused usability=FirmNonExecutable executable=false recovering=false flags=None bbo=(suppressed)

============================================================
SCENARIO: auction state tolerates locked/crossed raw book but suppresses executable view
============================================================
RAW        instrument=202 seq=1 type=PhaseUpdate flags=None
NORMALIZED instrument=202 seq=1 phase=ContinuousTrading usability=FirmExecutable executable=false recovering=false flags=None bbo=(suppressed)

RAW        instrument=202 seq=2 type=AuctionUpdate flags=None
NORMALIZED instrument=202 seq=2 phase=AuctionCall usability=IndicativeOnly executable=false recovering=false flags=None bbo=(suppressed) indicative=25000 imbalance=10000

RAW        instrument=202 seq=3 type=BookUpdate flags=None
NORMALIZED instrument=202 seq=3 phase=AuctionCall usability=IndicativeOnly executable=false recovering=false flags=None bbo=(suppressed) indicative=25000 imbalance=10000

RAW        instrument=202 seq=4 type=BookUpdate flags=None
NORMALIZED instrument=202 seq=4 phase=AuctionCall usability=IndicativeOnly executable=false recovering=false flags=CrossedBook bbo=(suppressed) indicative=25000 imbalance=10000

============================================================
SCENARIO: halt state while quote updates continue
============================================================
RAW        instrument=303 seq=1 type=PhaseUpdate flags=None
NORMALIZED instrument=303 seq=1 phase=Paused usability=FirmNonExecutable executable=false recovering=false flags=None bbo=(suppressed)

RAW        instrument=303 seq=2 type=BookUpdate flags=None
NORMALIZED instrument=303 seq=2 phase=Paused usability=FirmNonExecutable executable=false recovering=false flags=None bbo=(suppressed)

RAW        instrument=303 seq=3 type=BookUpdate flags=None
NORMALIZED instrument=303 seq=3 phase=Paused usability=FirmNonExecutable executable=false recovering=false flags=None bbo=(suppressed)

RAW        instrument=303 seq=4 type=HaltUpdate flags=None
NORMALIZED instrument=303 seq=4 phase=Halted usability=None executable=false recovering=false flags=HaltButQuotesFlow bbo=(suppressed)

RAW        instrument=303 seq=5 type=BookUpdate flags=HaltButQuotesFlow
NORMALIZED instrument=303 seq=5 phase=Halted usability=None executable=false recovering=false flags=HaltButQuotesFlow bbo=(suppressed)


aditya@singhm4  trading/market_feed_handler/market_anomalies_handler ➜ 
```