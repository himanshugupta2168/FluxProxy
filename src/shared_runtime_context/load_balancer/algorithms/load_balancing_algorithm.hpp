#pragma once

#include "loader/proxy_config.hpp"
#include "shared_runtime_context/load_balancer/upstream_runtime_state.hpp"

#include <cstddef>
#include <memory>

class ServerSelectionLease {
public:
    virtual ~ServerSelectionLease() = default;
};

struct AlgorithmSelection {
    std::size_t serverIndex{};
    std::shared_ptr<ServerSelectionLease> lease;
};

class LoadBalancingAlgorithm {
public:
    virtual ~LoadBalancingAlgorithm() = default;
    virtual AlgorithmSelection select(
        const UpstreamConfig& upstream,
        const std::shared_ptr<UpstreamRuntimeState>& runtimeState) = 0;
};

std::unique_ptr<LoadBalancingAlgorithm> makeRoundRobinAlgorithm();
std::unique_ptr<LoadBalancingAlgorithm> makeLeastConnectionsAlgorithm();
std::unique_ptr<LoadBalancingAlgorithm> makeRandomAlgorithm();
std::unique_ptr<LoadBalancingAlgorithm> makeWeightedLeastConnectionsAlgorithm();
std::unique_ptr<LoadBalancingAlgorithm> makeWeightedRandomAlgorithm();

struct ServerSelection {
    const UpstreamServer* server{};
    std::shared_ptr<ServerSelectionLease> lease;
};
