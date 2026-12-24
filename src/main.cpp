
#include <chrono>
#include <csignal>
#include <exception>
#include <iostream>
#include <string>
#include <thread>

#include "loader/yaml_config_loader.hpp"
#include "proxy_runtime/proxy_runtime.hpp"

namespace {

volatile std::sig_atomic_t shutdownRequested = 0;

void handleShutdownSignal(int) {
    shutdownRequested = 1;
}

} // namespace

int main(int argc, char* argv[]) {
    if (argc > 2) {
        std::cerr << "Usage: fluxproxy [config-file]\n";
        return 2;
    }

    const std::string configFilePath = argc == 2 ? argv[1] : "config/proxy.yaml";
    if (configFilePath.empty()) {
        std::cerr << "Error: Configuration file path is empty\n";
        return 2;
    }
    try {
        const YamlConfigLoader loader(configFilePath);
        const ProxyConfig config = loader.loadConfig();

        std::cout << "Successfully loaded configuration from " << configFilePath << '\n';
        ProxyRuntime runtime(config);
        std::signal(SIGINT, handleShutdownSignal);
        std::signal(SIGTERM, handleShutdownSignal);
        runtime.start();
        std::cout << "Proxy runtime started. Press Ctrl+C to stop.\n";

        while (shutdownRequested == 0) {
            std::this_thread::sleep_for(std::chrono::milliseconds(100));
        }

        runtime.end();
        std::cout << "Proxy runtime stopped.\n";
        return 0;
    } catch (const std::exception& error) {
        std::cerr << "Failed to start FluxProxy: " << error.what() << '\n';
        return 1;
    }
}
