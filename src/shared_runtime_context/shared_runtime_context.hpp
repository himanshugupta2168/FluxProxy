#pragma once

#include "loader/proxy_config.hpp"
#include "shared_runtime_context/load_balancer/upstream_runtime_state.hpp"
#include "shared_runtime_context/load_balancer/load_balancer.hpp"

#include <memory>
#include <stdexcept>
#include <string>
#include <unordered_map>

class SharedRuntimeContext {
public:
    explicit SharedRuntimeContext(const ProxyConfig& config)
        : config_(config), load_balancer_(config) {
        for (const auto& upstream : config.upstreams) {
            upstream_states_.emplace(
                upstream.name,
                std::make_shared<UpstreamRuntimeState>(upstream.servers.size()));
        }
    }

    [[nodiscard]] const ProxyConfig& config() const noexcept {
        return config_;
    }

    [[nodiscard]] ServerSelection selectServer(const UpstreamConfig& upstream) {
        const auto state = upstream_states_.find(upstream.name);
        if (state == upstream_states_.end()) {
            throw std::invalid_argument(
                "No runtime state for upstream '" + upstream.name + "'");
        }
        return load_balancer_.select(upstream, state->second);
    }

private:
    const ProxyConfig& config_;
    LoadBalancer load_balancer_;
    std::unordered_map<std::string, std::shared_ptr<UpstreamRuntimeState>> upstream_states_;
};