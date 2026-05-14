#pragma once

#include <cstdint>

namespace feed::anomalies_handler
{
    enum class RecoveryState : uint8_t 
    {
        Healthy,
        GapDetected,
        SnapshotRequested,
        SnapshotApplied,
        Recovered
    };

    struct RecoveryController 
    {
        RecoveryState state{RecoveryState::Healthy};

        uint64_t expected_next_seqno{1};
        uint64_t last_received_seqno{0};
        uint64_t last_applied_snapshot_seqno{0};

        bool needs_snapshot{false};

        bool observe_incremental_seqno(uint64_t seqno) 
        {
            if (last_received_seqno == 0) 
            {
                last_received_seqno = seqno;
                expected_next_seqno = seqno + 1;
                return true;
            }

            if (seqno != expected_next_seqno) 
            {
                state = RecoveryState::GapDetected;
                needs_snapshot = true;
                last_received_seqno = seqno;
                expected_next_seqno = seqno + 1;
                return false;
            }

            last_received_seqno = seqno;
            expected_next_seqno = seqno + 1;
            return true;
        }

        void mark_snapshot_requested() 
        {
            state = RecoveryState::SnapshotRequested;
            needs_snapshot = true;
        }

        void mark_snapshot_applied(uint64_t snapshot_seqno) 
        {
            state = RecoveryState::SnapshotApplied;
            last_applied_snapshot_seqno = snapshot_seqno;
            last_received_seqno = snapshot_seqno;
            expected_next_seqno = snapshot_seqno + 1;
            needs_snapshot = false;
        }

        void mark_recovered() 
        {
            state = RecoveryState::Recovered;
            needs_snapshot = false;
        }

        bool recovering() const 
        {
            return state == RecoveryState::GapDetected ||
                state == RecoveryState::SnapshotRequested ||
                state == RecoveryState::SnapshotApplied;
        }
    };
};