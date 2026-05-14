#include "replay_harness.hpp"

namespace feed::anomalies_handler 
{
    std::vector<ReplayScenario> ReplayHarness::build_scenarios() const 
    {
        return 
        {
            continuous_then_crossed_then_snapshot_recovery(),
            auction_with_locked_and_crossed_book(),
            halt_with_quotes_still_flowing()
        };
    }

    ReplayScenario ReplayHarness::continuous_then_crossed_then_snapshot_recovery() const 
    {
        ReplayScenario scenario;
        scenario.name = "gap -> recovery -> snapshot -> healthy continuous book";

        scenario.messages = 
        {
            PhaseUpdate
            {
                .instrument_id = 101,
                .exchange_phase_code = 2,
                .seqno = 1,
                .event_nanos = 100
            },
            BookLevelUpdate
            {
                .instrument_id = 101,
                .side = Side::Bid,
                .price_ticks = 10000,
                .qty = 500,
                .order_count = 3,
                .seqno = 2,
                .event_nanos = 110
            },
            BookLevelUpdate
            {
                .instrument_id = 101,
                .side = Side::Ask,
                .price_ticks = 10005,
                .qty = 400,
                .order_count = 2,
                .seqno = 3,
                .event_nanos = 120
            },

            // Missing seqno 4 intentionally.
            // This should put engine into recovery and request snapshot.
            BookLevelUpdate
            {
                .instrument_id = 101,
                .side = Side::Bid,
                .price_ticks = 10006,
                .qty = 900,
                .order_count = 5,
                .seqno = 5,
                .event_nanos = 140
            },

            // Snapshot repairs the book at seqno 5.
            SnapshotMessage
            {
                .instrument_id = 101,
                .levels = 
                {
                    SnapshotLevel{.side = Side::Bid, .price_ticks = 10001, .qty = 700, .order_count = 4},
                    SnapshotLevel{.side = Side::Ask, .price_ticks = 10007, .qty = 600, .order_count = 3}
                },
                .snapshot_seqno = 5,
                .event_nanos = 150
            },

            // Incremental resumes from snapshot_seqno + 1.
            BookLevelUpdate
            {
                .instrument_id = 101,
                .side = Side::Bid,
                .price_ticks = 10002,
                .qty = 800,
                .order_count = 4,
                .seqno = 6,
                .event_nanos = 160
            }
        };

        return scenario;
    }

    ReplayScenario ReplayHarness::auction_with_locked_and_crossed_book() const 
    {
        ReplayScenario scenario;
        scenario.name = "auction state tolerates locked/crossed raw book but suppresses executable view";

        scenario.messages = {
            PhaseUpdate
            {
                .instrument_id = 202,
                .exchange_phase_code = 1,
                .seqno = 1,
                .event_nanos = 100
            },
            AuctionUpdate
            {
                .instrument_id = 202,
                .active = true,
                .indicative_price_ticks = 25000,
                .uncross_price_ticks = 25000,
                .reference_price_ticks = 24995,
                .imbalance_qty = 10000,
                .paired_qty = 50000,
                .seqno = 2,
                .event_nanos = 110
            },
            BookLevelUpdate
            {
                .instrument_id = 202,
                .side = Side::Bid,
                .price_ticks = 25005,
                .qty = 1000,
                .order_count = 8,
                .seqno = 3,
                .event_nanos = 120
            },
            BookLevelUpdate
            {
                .instrument_id = 202,
                .side = Side::Ask,
                .price_ticks = 25000,
                .qty = 900,
                .order_count = 7,
                .seqno = 4,
                .event_nanos = 130
            }
        };

        return scenario;
    }

    ReplayScenario ReplayHarness::halt_with_quotes_still_flowing() const 
    {
        ReplayScenario scenario;
        scenario.name = "halt state while quote updates continue";

        scenario.messages = 
        {
            PhaseUpdate{
                .instrument_id = 303,
                .exchange_phase_code = 2,
                .seqno = 1,
                .event_nanos = 100
            },
            BookLevelUpdate
            {
                .instrument_id = 303,
                .side = Side::Bid,
                .price_ticks = 5000,
                .qty = 1200,
                .order_count = 5,
                .seqno = 2,
                .event_nanos = 110
            },
            BookLevelUpdate
            {
                .instrument_id = 303,
                .side = Side::Ask,
                .price_ticks = 5005,
                .qty = 1100,
                .order_count = 4,
                .seqno = 3,
                .event_nanos = 120
            },
            HaltUpdate
            {
                .instrument_id = 303,
                .halted = true,
                .seqno = 4,
                .event_nanos = 130
            },
            BookLevelUpdate
            {
                .instrument_id = 303,
                .side = Side::Bid,
                .price_ticks = 5001,
                .qty = 1300,
                .order_count = 6,
                .seqno = 5,
                .event_nanos = 140
            }
        };

        return scenario;
    }
} 