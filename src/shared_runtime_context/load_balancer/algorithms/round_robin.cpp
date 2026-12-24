#include "shared_runtime_context/load_balancer/algorithms/load_balancing_algorithm.hpp"

#include <mutex>
#include <stdexcept>

namespace {

class RoundRobinAlgorithm final : public LoadBalancingAlgorithm {
public:
    AlgorithmSelection select(
        const UpstreamConfig& upstream,
        const std::shared_ptr<UpstreamRuntimeState>& runtimeState) override {
        if (upstream.servers.empty()) {
            throw std::invalid_argument("Cannot select a server from an empty upstream");
        }
        std::lock_guard lock(runtimeState->mutex);
        // Plain round-robin gives each server one turn; configured weights are ignored.
        const auto selected = runtimeState->nextRoundRobinIndex;
        runtimeState->nextRoundRobinIndex =
            (selected + 1) % upstream.servers.size();
        return {selected, {}};
    }
};

} // namespace

std::unique_ptr<LoadBalancingAlgorithm> makeRoundRobinAlgorithm() {
    return std::make_unique<RoundRobinAlgorithm>();
}