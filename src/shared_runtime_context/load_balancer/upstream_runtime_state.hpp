#pragma once

#include <cstddef>
#include <mutex>
#include <vector>

// Shared by every worker handling this upstream; the mutex protects cursors and active counts.
struct UpstreamRuntimeState {
    explicit UpstreamRuntimeState(std::size_t serverCount)
        : activeRequests(serverCount, 0) {}

    std::mutex mutex;
    std::vector<std::size_t> activeRequests;
    std::size_t nextRoundRobinIndex{};
    std::size_t nextTieBreakIndex{};
};
