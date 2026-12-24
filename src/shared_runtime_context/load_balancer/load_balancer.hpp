#pragma once

#include "loader/proxy_config.hpp"
#include "shared_runtime_context/load_balancer/algorithms/load_balancing_algorithm.hpp"

#include <memory>
#include <string>
#include <unordered_map>

class LoadBalancer {
public:
    explicit LoadBalancer(const ProxyConfig& config);

    [[nodiscard]] ServerSelection select(
        const UpstreamConfig& upstream,
        const std::shared_ptr<UpstreamRuntimeState>& runtimeState);

private:
    std::unordered_map<std::string, std::unique_ptr<LoadBalancingAlgorithm>> algorithms_;
};