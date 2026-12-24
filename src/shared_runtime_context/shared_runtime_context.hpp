#pragma once

#include "loader/proxy_config.hpp"

class SharedRuntimeContext {
public:
    explicit SharedRuntimeContext(const ProxyConfig& config) noexcept : config_(config) {}

    [[nodiscard]] const ProxyConfig& config() const noexcept {
        return config_;
    }

private:
    const ProxyConfig& config_;
};