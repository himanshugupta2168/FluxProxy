#include "proxy_runtime.hpp"

#include <stdexcept>

ProxyRuntime::ProxyRuntime(const ProxyConfig& config)
    : config_(config),
      shared_runtime_context_(config_),
      tcp_server_(io_context_, config_, shared_runtime_context_) {}

ProxyRuntime::~ProxyRuntime() {
    end();
}

void ProxyRuntime::start() {
    if (started_) {
        throw std::logic_error("Proxy runtime is already started");
    }

    io_context_.restart();
    tcp_server_.start();
    try {
        workers_pool_.start(io_context_, 4);
    } catch (...) {
        tcp_server_.stop();
        throw;
    }
    started_ = true;
}

void ProxyRuntime::end() noexcept {
    if (!started_) {
        return;
    }

    workers_pool_.stop();
    tcp_server_.stop();
    started_ = false;
}