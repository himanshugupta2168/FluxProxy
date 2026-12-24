#include "shared_runtime_context/load_balancer/algorithms/load_balancing_algorithm.hpp"

#include <limits>
#include <mutex>
#include <stdexcept>
#include <utility>

namespace {

// A selection lease releases its active-request count when the async request ends.
class ActiveRequestLease final : public ServerSelectionLease {
public:
    ActiveRequestLease(
        std::shared_ptr<UpstreamRuntimeState> runtimeState,
        std::size_t serverIndex)
        : runtimeState_(std::move(runtimeState)), serverIndex_(serverIndex) {}

    ~ActiveRequestLease() override {
        std::lock_guard lock(runtimeState_->mutex);
        --runtimeState_->activeRequests[serverIndex_];
    }

private:
    std::shared_ptr<UpstreamRuntimeState> runtimeState_;
    std::size_t serverIndex_;
};

class LeastConnectionsAlgorithm final : public LoadBalancingAlgorithm {
public:
    explicit LeastConnectionsAlgorithm(bool weighted) : weighted_(weighted) {}

    AlgorithmSelection select(
        const UpstreamConfig& upstream,
        const std::shared_ptr<UpstreamRuntimeState>& runtimeState) override {
        if (upstream.servers.empty()) {
            throw std::invalid_argument("Cannot select a server from an empty upstream");
        }
        if (runtimeState->activeRequests.size() != upstream.servers.size()) {
            throw std::invalid_argument("Upstream runtime state does not match its server list");
        }

        std::lock_guard lock(runtimeState->mutex);
        std::size_t selected = runtimeState->nextTieBreakIndex;
        long double bestLoad = std::numeric_limits<long double>::infinity();

        for (std::size_t offset = 0; offset < upstream.servers.size(); ++offset) {
            const auto index =
                (runtimeState->nextTieBreakIndex + offset) % upstream.servers.size();
            const auto& server = upstream.servers[index];
            if (weighted_ && server.weight == 0) {
                throw std::invalid_argument(
                    "Weighted least-connections requires positive server weights");
            }

            long double load =
                static_cast<long double>(runtimeState->activeRequests[index]);
            if (weighted_) {
                // Normalize active requests so higher-weight servers can carry more load.
                load /= static_cast<long double>(server.weight);
            }
            if (load < bestLoad) {
                bestLoad = load;
                selected = index;
            }
        }

        if (runtimeState->activeRequests[selected] ==
            std::numeric_limits<std::size_t>::max()) {
            throw std::overflow_error("Active upstream request count overflow");
        }
        ++runtimeState->activeRequests[selected];
        // Rotate ties so equal-load servers are not biased toward index zero.
        runtimeState->nextTieBreakIndex = (selected + 1) % upstream.servers.size();

        try {
            auto lease = std::make_shared<ActiveRequestLease>(runtimeState, selected);
            return {selected, std::move(lease)};
        } catch (...) {
            --runtimeState->activeRequests[selected];
            throw;
        }
    }

private:
    bool weighted_;
};

} // namespace

std::unique_ptr<LoadBalancingAlgorithm> makeLeastConnectionsAlgorithm() {
    return std::make_unique<LeastConnectionsAlgorithm>(false);
}

std::unique_ptr<LoadBalancingAlgorithm> makeWeightedLeastConnectionsAlgorithm() {
    return std::make_unique<LeastConnectionsAlgorithm>(true);
}
