#pragma once

#include "messages.hpp"

#include <string>
#include <vector>

namespace feed::anomalies_handler 
{

    struct ReplayScenario 
    {
        std::string name;
        std::vector<Message> messages;
    };

    class ReplayHarness 
    {
        public:
            std::vector<ReplayScenario> build_scenarios() const;

        private:
            ReplayScenario continuous_then_crossed_then_snapshot_recovery() const;
            ReplayScenario auction_with_locked_and_crossed_book() const;
            ReplayScenario halt_with_quotes_still_flowing() const;
    };

} // namespace fh9