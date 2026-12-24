#pragma once

#include "loader/proxy_config.hpp"
#include "shared_runtime_context/shared_runtime_context.hpp"

#include <boost/asio/io_context.hpp>
#include <boost/asio/ip/tcp.hpp>
#include <boost/asio/strand.hpp>

#include <functional>
#include <memory>

class Forwarder : public std::enable_shared_from_this<Forwarder> {
public:
    using OnClose = std::function<void(Forwarder*)>;

    Forwarder(
        boost::asio::io_context& ioContext,
        boost::asio::ip::tcp::socket socket,
        boost::asio::strand<boost::asio::io_context::executor_type> strand,
        const ProxyConfig& config,
        SharedRuntimeContext& sharedRuntimeContext,
        OnClose onClose);
    ~Forwarder();

    void start();
    void stop() noexcept;

private:
    class Impl;
    std::unique_ptr<Impl> impl_;
};
