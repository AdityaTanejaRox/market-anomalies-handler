#pragma once

#include <cstdint>
#include <optional>

namespace feed::anomalies_handler
{

using InstrumentId = uint32_t;

enum class Side : uint8_t {
    Bid,
    Ask
};

enum class TradingPhase : uint8_t {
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

enum class QuoteUsability : uint8_t {
    None,
    IndicativeOnly,
    FirmNonExecutable,
    FirmExecutable
};

enum class MarketAnomaly : uint32_t {
    None               = 0,
    LockedBook         = 1u << 0,
    CrossedBook        = 1u << 1,
    HaltButQuotesFlow  = 1u << 2,
    QuotesWithoutState = 1u << 3,
    InvalidAuctionData = 1u << 4,
    StaleBook          = 1u << 5,
    RecoveryMode       = 1u << 6,
    SequenceGap        = 1u << 7,
    SnapshotApplied    = 1u << 8,
    SnapshotRequested  = 1u << 9
};

inline uint32_t to_flag(MarketAnomaly anomaly) {
    return static_cast<uint32_t>(anomaly);
}

inline bool has_flag(uint32_t flags, MarketAnomaly anomaly) {
    return (flags & to_flag(anomaly)) != 0;
}

struct TopOfBook {
    int64_t best_bid_ticks{0};
    uint64_t best_bid_qty{0};
    int64_t best_ask_ticks{0};
    uint64_t best_ask_qty{0};
};

struct AuctionInfo {
    bool active{false};
    int64_t indicative_price_ticks{0};
    int64_t uncross_price_ticks{0};
    int64_t reference_price_ticks{0};
    int64_t imbalance_qty{0};
    uint64_t paired_qty{0};
};

struct NormalizedMarketView {
    InstrumentId instrument_id{0};

    TradingPhase phase{TradingPhase::Unknown};
    QuoteUsability quote_usability{QuoteUsability::None};

    std::optional<int64_t> best_bid_ticks;
    std::optional<uint64_t> best_bid_qty;
    std::optional<int64_t> best_ask_ticks;
    std::optional<uint64_t> best_ask_qty;

    std::optional<int64_t> indicative_auction_price_ticks;
    std::optional<int64_t> auction_imbalance_qty;

    uint32_t anomaly_flags{0};

    bool is_executable{false};
    bool is_recovering{false};

    uint64_t exchange_seqno{0};
    uint64_t event_nanos{0};
};

inline const char* to_string(TradingPhase phase) {
    switch (phase) {
        case TradingPhase::Unknown: return "Unknown";
        case TradingPhase::PreOpen: return "PreOpen";
        case TradingPhase::OpeningAuction: return "OpeningAuction";
        case TradingPhase::AuctionCall: return "AuctionCall";
        case TradingPhase::ContinuousTrading: return "ContinuousTrading";
        case TradingPhase::VolatilityAuction: return "VolatilityAuction";
        case TradingPhase::IntradayAuction: return "IntradayAuction";
        case TradingPhase::ClosingAuction: return "ClosingAuction";
        case TradingPhase::Halted: return "Halted";
        case TradingPhase::Paused: return "Paused";
        case TradingPhase::PostClose: return "PostClose";
        case TradingPhase::Closed: return "Closed";
    }

    return "Unknown";
}

inline const char* to_string(QuoteUsability usability) {
    switch (usability) {
        case QuoteUsability::None: return "None";
        case QuoteUsability::IndicativeOnly: return "IndicativeOnly";
        case QuoteUsability::FirmNonExecutable: return "FirmNonExecutable";
        case QuoteUsability::FirmExecutable: return "FirmExecutable";
    }

    return "None";
}

} 