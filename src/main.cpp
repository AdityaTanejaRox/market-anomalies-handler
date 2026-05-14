#include "anomaly_event.hpp"
#include "instrument_state_engine.hpp"
#include "replay_harness.hpp"
#include "types.hpp"
#include "venue_policy.hpp"

#include <iostream>
#include <memory>
#include <string>

using namespace feed::anomalies_handler;

static const char* raw_event_type_to_string(RawEventType type) 
{
    switch (type) {
        case RawEventType::BookUpdate: return "BookUpdate";
        case RawEventType::BookReset: return "BookReset";
        case RawEventType::Snapshot: return "Snapshot";
        case RawEventType::PhaseUpdate: return "PhaseUpdate";
        case RawEventType::HaltUpdate: return "HaltUpdate";
        case RawEventType::AuctionUpdate: return "AuctionUpdate";
        case RawEventType::GapDetected: return "GapDetected";
        case RawEventType::SnapshotRequested: return "SnapshotRequested";
        case RawEventType::SnapshotApplied: return "SnapshotApplied";
    }

    return "Unknown";
}

static void print_flags(uint32_t flags) 
{
    bool printed = false;

    auto emit = [&](MarketAnomaly anomaly, const char* name) 
    {
        if (has_flag(flags, anomaly)) 
        {
            if (printed) 
            {
                std::cout << "|";
            }

            std::cout << name;
            printed = true;
        }
    };

    emit(MarketAnomaly::LockedBook, "LockedBook");
    emit(MarketAnomaly::CrossedBook, "CrossedBook");
    emit(MarketAnomaly::HaltButQuotesFlow, "HaltButQuotesFlow");
    emit(MarketAnomaly::QuotesWithoutState, "QuotesWithoutState");
    emit(MarketAnomaly::InvalidAuctionData, "InvalidAuctionData");
    emit(MarketAnomaly::StaleBook, "StaleBook");
    emit(MarketAnomaly::RecoveryMode, "RecoveryMode");
    emit(MarketAnomaly::SequenceGap, "SequenceGap");
    emit(MarketAnomaly::SnapshotApplied, "SnapshotApplied");
    emit(MarketAnomaly::SnapshotRequested, "SnapshotRequested");

    if (!printed) {
        std::cout << "None";
    }
}

static void print_normalized_view(const NormalizedMarketView& view) 
{
    std::cout
        << "NORMALIZED "
        << "instrument=" << view.instrument_id
        << " seq=" << view.exchange_seqno
        << " phase=" << to_string(view.phase)
        << " usability=" << to_string(view.quote_usability)
        << " executable=" << (view.is_executable ? "true" : "false")
        << " recovering=" << (view.is_recovering ? "true" : "false")
        << " flags=";

    print_flags(view.anomaly_flags);

    if (view.best_bid_ticks && view.best_ask_ticks) 
    {
        std::cout
            << " bbo=("
            << *view.best_bid_ticks << "@" << *view.best_bid_qty
            << " / "
            << *view.best_ask_ticks << "@" << *view.best_ask_qty
            << ")";
    } 
    else 
    {
        std::cout << " bbo=(suppressed)";
    }

    if (view.indicative_auction_price_ticks) 
    {
        std::cout << " indicative=" << *view.indicative_auction_price_ticks;
    }

    if (view.auction_imbalance_qty) 
    {
        std::cout << " imbalance=" << *view.auction_imbalance_qty;
    }

    std::cout << '\n';
}

static void drain_publishers(InstrumentStateEngine& engine) 
{
    while (auto raw = engine.raw_publisher().pop()) 
    {
        std::cout
            << "RAW        "
            << "instrument=" << raw->instrument_id
            << " seq=" << raw->seqno
            << " type=" << raw_event_type_to_string(raw->type)
            << " flags=";

        print_flags(raw->flags);
        std::cout << '\n';
    }

    while (auto normalized = engine.normalized_publisher().pop()) 
    {
        print_normalized_view(*normalized);
    }
}

int main(int argc, char** argv) 
{
    std::string venue = "equities";

    if (argc >= 2) 
    {
        venue = argv[1];
    }

    auto policy = make_venue_policy(venue);

    std::cout << "market_anomalies_handler\n";
    std::cout << "venue_policy=" << policy->venue_name() << "\n\n";

    ReplayHarness harness;
    const auto scenarios = harness.build_scenarios();

    for (const auto& scenario : scenarios) 
    {
        std::cout << "============================================================\n";
        std::cout << "SCENARIO: " << scenario.name << "\n";
        std::cout << "============================================================\n";

        InstrumentStateEngine engine(*policy);

        for (const auto& msg : scenario.messages) 
        {
            engine.on_message(msg);
            drain_publishers(engine);
            std::cout << '\n';
        }
    }

    return 0;
}