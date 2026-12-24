#include "yaml_config_loader.hpp"

#include <yaml-cpp/yaml.h>

#include <cstdint>
#include <limits>
#include <stdexcept>
#include <string>
#include <unordered_set>
#include <utility>
#include <iostream>

namespace {

    //common utility function to read and validate yaml node.
YAML::Node requireNode(const YAML::Node& parent,const std::string& key) {
    if (!parent.IsMap()) {
        throw std::runtime_error("Expected a mapping while looking at '" + key + "'");
    }

    const YAML::Node node = parent[key];
    if (!node.IsDefined()) {
        throw std::runtime_error("Missing required field '" + key + "'");
    }
    return node;
}

template <typename T>

// generic function to read a value of type T from a YAML node, with error handling for missing or invalid values.
T readValue(const YAML::Node& parent, const std::string& key, const std::string& context) {
    const YAML::Node node = requireNode(parent, key);
    if (!node.IsScalar()) {
        //checks if only a single value is present in the node or not.
        throw std::runtime_error("Expected a scalar at '" + context + "." + key + "'");
    }

    try {
        return node.as<T>();
    } catch (const YAML::Exception& error) {
        throw std::runtime_error(
            "Invalid value at '" + context + "." + key + "': " + error.what());
    }
}

void requireSequence(const YAML::Node& node, const std::string& context) {
    if (!node.IsSequence()) {
        throw std::runtime_error("Expected a sequence at '" + context + "'");
    }
}

std::size_t readPositiveSize(
    const YAML::Node& parent,
    const std::string& key,
    const std::string& context) {
    const auto value = readValue<std::int64_t>(parent, key, context);
    if (value <= 0 ||
        static_cast<std::uint64_t>(value) > std::numeric_limits<std::size_t>::max()) {
        throw std::runtime_error("'" + context + "." + key + "' must be a positive size");
    }
    return static_cast<std::size_t>(value);
}

std::uint16_t readPort(
    const YAML::Node& parent,
    const std::string& key,
    const std::string& context) {
    // Check the wider signed value before narrowing it to a port.
    const auto value = readValue<std::int64_t>(parent, key, context);
    if (value < 1 || value > std::numeric_limits<std::uint16_t>::max()) {
        throw std::runtime_error("'" + context + "." + key + "' must be between 1 and 65535");
    }
    return static_cast<std::uint16_t>(value);
}

std::uint32_t readOptionalWeight(
    const YAML::Node& parent,
    const std::string& context) {
    if (!parent.IsMap()) {
        throw std::runtime_error("Expected a mapping while looking at '" + context + ".weight'");
    }

    const YAML::Node node = parent["weight"];
    if (!node.IsDefined()) {
        // Unweighted strategies do not need a configured weight.
        return 0;
    }
    if (!node.IsScalar()) {
        throw std::runtime_error("Expected a scalar at '" + context + ".weight'");
    }

    std::int64_t value;
    try {
        value = node.as<std::int64_t>();
    } catch (const YAML::Exception& error) {
        throw std::runtime_error(
            "Invalid value at '" + context + ".weight': " + error.what());
    }
    if (value < 0 || static_cast<std::uint64_t>(value) >
            std::numeric_limits<std::uint32_t>::max()) {
        throw std::runtime_error(
            "'" + context + ".weight' must be between 0 and 4294967295");
    }
    return static_cast<std::uint32_t>(value);
}

bool requiresPositiveWeights(LoadBalancingStrategy strategy) {
    return strategy == LoadBalancingStrategy::WeightedLeastConnections ||
        strategy == LoadBalancingStrategy::WeightedRandom;
}

LoadBalancingStrategy readAlgorithm(const YAML::Node& parent, const std::string& context) {
    // Convert the YAML token once so the rest of the program uses the enum.
    const std::string value = readValue<std::string>(parent, "algorithm", context);
    if (value == "round_robin") {
        return LoadBalancingStrategy::RoundRobin;
    }
    if (value == "least_connections") {
        return LoadBalancingStrategy::LeastConnections;
    }
    if (value == "random") {
        return LoadBalancingStrategy::Random;
    }
    if (value == "weighted_least_connections") {
        return LoadBalancingStrategy::WeightedLeastConnections;
    }
    if (value == "weighted_random") {
        return LoadBalancingStrategy::WeightedRandom;
    }
    throw std::runtime_error("Unsupported load-balancing algorithm '" + value + "'");
}

} // namespace

YamlConfigLoader::YamlConfigLoader(std::string configFilePath)
    : configFilePath_(std::move(configFilePath)) {}

ProxyConfig YamlConfigLoader::loadConfig() const {
    try {
        const YAML::Node root = YAML::LoadFile(configFilePath_);
        if (!root.IsMap()) {
            throw std::runtime_error("The YAML configuration root must be a mapping");
        }

        ProxyConfig config;

        const YAML::Node server = requireNode(root, "server");
        config.server_settings.host = readValue<std::string>(server, "host", "server");
        config.server_settings.port = readPort(server, "port", "server");
        config.server_settings.max_connections =
            readPositiveSize(server, "max_connections", "server");

        const YAML::Node proxy = requireNode(root, "proxy");
        config.proxy_settings.buffer_size = readPositiveSize(proxy, "buffer_size", "proxy");

        const YAML::Node routes = requireNode(root, "routes");
        requireSequence(routes, "routes");
        for (std::size_t i = 0; i < routes.size(); ++i) {
            const YAML::Node route = routes[i];
            const std::string context = "routes[" + std::to_string(i) + "]";
            RouteConfig routeConfig{
                readValue<std::string>(route, "path", context),
                readValue<std::string>(route, "upstream", context)
            };
            if (routeConfig.path.empty() || routeConfig.upstream.empty()) {
                throw std::runtime_error(context + " path and upstream must not be empty");
            }
            config.routes.push_back(std::move(routeConfig));
        }

        const YAML::Node upstreams = requireNode(root, "upstreams");
        requireSequence(upstreams, "upstreams");
        std::unordered_set<std::string> upstreamNames;
        for (std::size_t i = 0; i < upstreams.size(); ++i) {
            const YAML::Node upstream = upstreams[i];
            const std::string context = "upstreams[" + std::to_string(i) + "]";

            UpstreamConfig upstreamConfig;
            upstreamConfig.name = readValue<std::string>(upstream, "name", context);
            if (upstreamConfig.name.empty()) {
                throw std::runtime_error(context + ".name must not be empty");
            }
            if (!upstreamNames.insert(upstreamConfig.name).second) {
                throw std::runtime_error("Duplicate upstream name '" + upstreamConfig.name + "'");
            }
            upstreamConfig.algorithm = readAlgorithm(upstream, context);

            auto timeout = readValue<std::int64_t>(upstream, "timeout", context);
            if (!timeout){
                timeout=30;
                std::cerr << "Warning: " << context << ".timeout is not specified. Using default timeout of 30 seconds." << std::endl;
            }
            if (timeout == 0) {
                throw std::runtime_error(context + ".timeout must be greater than zero");
            }
            // The YAML timeout values are expressed in seconds.
            upstreamConfig.timeout = std::chrono::seconds{timeout};

            const YAML::Node servers = requireNode(upstream, "servers");
            requireSequence(servers, context + ".servers");
            if (servers.size() == 0) {
                throw std::runtime_error(context + ".servers must not be empty");
            }

            for (std::size_t j = 0; j < servers.size(); ++j) {
                const YAML::Node serverNode = servers[j];
                const std::string serverContext =
                    context + ".servers[" + std::to_string(j) + "]";
                const auto weight = readOptionalWeight(serverNode, serverContext);
                if (requiresPositiveWeights(upstreamConfig.algorithm) && weight == 0) {
                    throw std::runtime_error(
                        serverContext +
                        ".weight must be greater than zero for the selected algorithm");
                }

                UpstreamServer upstreamServer{
                    readValue<std::string>(serverNode, "host", serverContext),
                    readPort(serverNode, "port", serverContext),
                    weight
                };
                if (upstreamServer.host.empty()) {
                    throw std::runtime_error(serverContext + ".host must not be empty");
                }
                upstreamConfig.servers.push_back(std::move(upstreamServer));
            }

            config.upstreams.push_back(std::move(upstreamConfig));
        }

        // Check routes after collecting names so declaration order does not matter.
        for (const auto& route : config.routes) {
            if (upstreamNames.find(route.upstream) == upstreamNames.end()) {
                throw std::runtime_error(
                    "Route '" + route.path + "' refers to unknown upstream '" +
                    route.upstream + "'");
            }
        }

        return config;
    } catch (const YAML::Exception& error) {
        throw std::runtime_error(
            "Failed to load YAML config '" + configFilePath_ + "': " + error.what());
    }
}

