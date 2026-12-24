#pragma once

#include <chrono>
#include <cstddef>
#include <cstdint>
#include <string>
#include <vector>

struct ServerSettings {
    std::string host;
    std::uint16_t port{};
    std::size_t max_connections{};
};

struct ProxySettings {
    std::size_t buffer_size{};
};

struct RouteConfig {
    std::string path;
    std::string upstream;
};

enum class LoadBalancingStrategy {
    RoundRobin,
    LeastConnections,
    Random,
    WeightedLeastConnections,
    WeightedRandom
};

struct UpstreamServer {
    std::string host;
    std::uint16_t port{};
    std::uint32_t weight{};
};

struct UpstreamConfig {
    std::string name;
    std::vector<UpstreamServer> servers;
    LoadBalancingStrategy algorithm{LoadBalancingStrategy::RoundRobin};
    std::chrono::seconds timeout{};
};

struct ProxyConfig {
    ServerSettings server_settings;
    ProxySettings proxy_settings;
    std::vector<RouteConfig> routes;
    std::vector<UpstreamConfig> upstreams;
};