#include "shared_runtime_context/load_balancer/load_balancer.hpp"

#include <stdexcept>
#include <utility>

namespace {

std::unique_ptr<LoadBalancingAlgorithm> makeAlgorithm(LoadBalancingStrategy strategy) {
    // Resolve the configured strategy once when the runtime is constructed.
    switch (strategy) {
    case LoadBalancingStrategy::RoundRobin:
        return makeRoundRobinAlgorithm();
    case LoadBalancingStrategy::LeastConnections:
        return makeLeastConnectionsAlgorithm();
    case LoadBalancingStrategy::Random:
        return makeRandomAlgorithm();
    case LoadBalancingStrategy::WeightedLeastConnections:
        return makeWeightedLeastConnectionsAlgorithm();
    case LoadBalancingStrategy::WeightedRandom:
        return makeWeightedRandomAlgorithm();
    }
    throw std::invalid_argument("Unsupported load-balancing strategy");
}

} // namespace

LoadBalancer::LoadBalancer(const ProxyConfig& config) {
    // Keep one strategy instance per upstream for reuse by all worker threads.
    for (const auto& upstream : config.upstreams) {
        auto [item, inserted] =
            algorithms_.emplace(upstream.name, makeAlgorithm(upstream.algorithm));
        if (!inserted) {
            throw std::invalid_argument("Duplicate upstream name '" + upstream.name + "'");
        }
    }
}

ServerSelection LoadBalancer::select(
    const UpstreamConfig& upstream,
    const std::shared_ptr<UpstreamRuntimeState>& runtimeState) {
    const auto algorithm = algorithms_.find(upstream.name);
    if (algorithm == algorithms_.end()) {
        throw std::invalid_argument("No load-balancing strategy for upstream '" +
            upstream.name + "'");
    }

    auto selection = algorithm->second->select(upstream, runtimeState);
    if (selection.serverIndex >= upstream.servers.size()) {
        throw std::logic_error("Load-balancing algorithm returned an invalid server index");
    }
    // Keep any active-request lease alive through the caller's asynchronous request.
    return {&upstream.servers[selection.serverIndex], std::move(selection.lease)};
}