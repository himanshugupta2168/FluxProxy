#include "loader/yaml_config_loader.hpp"
#include "shared_runtime_context/shared_runtime_context.hpp"

#include <algorithm>
#include <array>
#include <atomic>
#include <stdexcept>
#include <string>
#include <thread>
#include <utility>
#include <vector>

namespace {

void require(bool condition, const std::string& message) {
    if (!condition) {
        throw std::runtime_error(message);
    }
}

UpstreamConfig makeUpstream(
    std::string name,
    LoadBalancingStrategy strategy,
    const std::vector<std::uint32_t>& weights) {
    UpstreamConfig upstream;
    upstream.name = std::move(name);
    upstream.algorithm = strategy;
    for (std::size_t i = 0; i < weights.size(); ++i) {
        upstream.servers.push_back(
            {"127.0.0.1", static_cast<std::uint16_t>(8000 + i), weights[i]});
    }
    return upstream;
}

void testRoundRobinIgnoresWeights() {
    ProxyConfig config;
    config.upstreams.push_back(makeUpstream(
        "round-robin", LoadBalancingStrategy::RoundRobin, {10, 0, 3}));
    SharedRuntimeContext context(config);
    const auto& upstream = config.upstreams.front();

    for (std::size_t i = 0; i < 9; ++i) {
        const auto selection = context.selectServer(upstream);
        require(selection.server == &upstream.servers[i % 3],
            "Round-robin should cycle evenly and ignore weights");
    }
}

void testRoundRobinStateIsSharedAcrossWorkers() {
    ProxyConfig config;
    config.upstreams.push_back(makeUpstream(
        "concurrent-round-robin", LoadBalancingStrategy::RoundRobin, {0, 0, 0}));
    SharedRuntimeContext context(config);
    const auto& upstream = config.upstreams.front();
    std::array<std::atomic_size_t, 3> selections{};
    std::vector<std::thread> workers;

    for (std::size_t worker = 0; worker < 4; ++worker) {
        workers.emplace_back([&] {
            for (std::size_t i = 0; i < 300; ++i) {
                const auto selection = context.selectServer(upstream);
                const auto index =
                    static_cast<std::size_t>(selection.server->port - 8000);
                ++selections[index];
            }
        });
    }
    for (auto& worker : workers) {
        worker.join();
    }

    const auto minimum = std::min({selections[0].load(), selections[1].load(),
        selections[2].load()});
    const auto maximum = std::max({selections[0].load(), selections[1].load(),
        selections[2].load()});
    require(maximum - minimum <= 1,
        "Concurrent workers should share the round-robin cursor");
}

void testRandomSelectsConfiguredServer() {
    ProxyConfig config;
    config.upstreams.push_back(makeUpstream(
        "random", LoadBalancingStrategy::Random, {0, 0, 0}));
    SharedRuntimeContext context(config);
    const auto& upstream = config.upstreams.front();

    for (std::size_t i = 0; i < 100; ++i) {
        const auto selection = context.selectServer(upstream);
        const auto found = std::any_of(
            upstream.servers.begin(),
            upstream.servers.end(),
            [&selection](const UpstreamServer& server) { return &server == selection.server; });
        require(found,
            "Random selection must return one of the configured servers");
    }
}

void testLeastConnectionsTracksActiveRequests() {
    ProxyConfig config;
    config.upstreams.push_back(makeUpstream(
        "least-connections", LoadBalancingStrategy::LeastConnections, {0, 0}));
    SharedRuntimeContext context(config);
    const auto& upstream = config.upstreams.front();

    auto first = context.selectServer(upstream);
    require(first.server == &upstream.servers[0],
        "Least-connections should select the first server to break an initial tie");
    auto second = context.selectServer(upstream);
    require(second.server == &upstream.servers[1],
        "Least-connections should avoid a server with an active request");

    first = {};
    auto third = context.selectServer(upstream);
    require(third.server == &upstream.servers[0],
        "Releasing a selection should reduce that server's active count");
}

void testWeightedLeastConnectionsNormalizesByWeight() {
    ProxyConfig config;
    config.upstreams.push_back(makeUpstream(
        "weighted-least",
        LoadBalancingStrategy::WeightedLeastConnections,
        {1, 2}));
    SharedRuntimeContext context(config);
    const auto& upstream = config.upstreams.front();

    auto first = context.selectServer(upstream);
    auto second = context.selectServer(upstream);
    auto third = context.selectServer(upstream);

    require(first.server == &upstream.servers[0],
        "Weighted least-connections should use stable tie-breaking");
    require(second.server == &upstream.servers[1] &&
            third.server == &upstream.servers[1],
        "Weighted least-connections should prefer the server with lower normalized load");
}

void testWeightedRandomSupportsSingleServer() {
    ProxyConfig config;
    config.upstreams.push_back(makeUpstream(
        "weighted-random", LoadBalancingStrategy::WeightedRandom, {7}));
    SharedRuntimeContext context(config);
    const auto& upstream = config.upstreams.front();

    const auto selection = context.selectServer(upstream);
    require(selection.server == &upstream.servers.front(),
        "Weighted random should select the configured server");
}

void testSampleConfigUsesOptionalAndWeightedWeights() {
    const auto config = YamlConfigLoader("config/proxy.yaml").loadConfig();
    require(config.upstreams.size() == 2,
        "The sample config should contain both configured upstreams");
    require(config.upstreams[0].algorithm == LoadBalancingStrategy::RoundRobin &&
            config.upstreams[0].servers[0].weight == 0 &&
            config.upstreams[0].servers[1].weight == 0,
        "Missing weights should default to zero for unweighted strategies");
    require(config.upstreams[1].algorithm ==
                LoadBalancingStrategy::WeightedLeastConnections &&
            config.upstreams[1].servers[0].weight == 3 &&
            config.upstreams[1].servers[1].weight == 1,
        "The sample weighted strategy should load its configured weights");
}

} // namespace

int main() {
    testRoundRobinIgnoresWeights();
    testRoundRobinStateIsSharedAcrossWorkers();
    testRandomSelectsConfiguredServer();
    testLeastConnectionsTracksActiveRequests();
    testWeightedLeastConnectionsNormalizesByWeight();
    testWeightedRandomSupportsSingleServer();
    testSampleConfigUsesOptionalAndWeightedWeights();
}
