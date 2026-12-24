#include "shared_runtime_context/load_balancer/algorithms/load_balancing_algorithm.hpp"

#include <mutex>
#include <random>
#include <stdexcept>
#include <vector>

namespace {

class RandomAlgorithm final : public LoadBalancingAlgorithm {
public:
    AlgorithmSelection select(
        const UpstreamConfig& upstream,
        const std::shared_ptr<UpstreamRuntimeState>&) override {
        if (upstream.servers.empty()) {
            throw std::invalid_argument("Cannot select a server from an empty upstream");
        }

        std::lock_guard lock(mutex_);
        std::uniform_int_distribution<std::size_t> distribution(
            0, upstream.servers.size() - 1);
        return {distribution(engine_), {}};
    }

private:
    std::mutex mutex_;
    std::mt19937 engine_{std::random_device{}()};
};

class WeightedRandomAlgorithm final : public LoadBalancingAlgorithm {
public:
    AlgorithmSelection select(
        const UpstreamConfig& upstream,
        const std::shared_ptr<UpstreamRuntimeState>&) override {
        if (upstream.servers.empty()) {
            throw std::invalid_argument("Cannot select a server from an empty upstream");
        }

        std::vector<double> weights;
        weights.reserve(upstream.servers.size());
        for (const auto& server : upstream.servers) {
            if (server.weight == 0) {
                throw std::invalid_argument(
                    "Weighted random requires positive server weights");
            }
            weights.push_back(static_cast<double>(server.weight));
        }

        std::lock_guard lock(mutex_);
        // The discrete distribution selects each server in proportion to its weight.
        std::discrete_distribution<std::size_t> distribution(
            weights.begin(), weights.end());
        return {distribution(engine_), {}};
    }

private:
    std::mutex mutex_;
    std::mt19937 engine_{std::random_device{}()};
};

} // namespace

std::unique_ptr<LoadBalancingAlgorithm> makeRandomAlgorithm() {
    return std::make_unique<RandomAlgorithm>();
}

std::unique_ptr<LoadBalancingAlgorithm> makeWeightedRandomAlgorithm() {
    return std::make_unique<WeightedRandomAlgorithm>();
}
