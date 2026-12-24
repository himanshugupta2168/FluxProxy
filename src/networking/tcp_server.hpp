#pragma once

#include "loader/proxy_config.hpp"
#include "shared_runtime_context/shared_runtime_context.hpp"

#include <boost/asio/io_context.hpp>
#include <boost/asio/ip/tcp.hpp>
#include <boost/asio/strand.hpp>

#include <functional>
#include <memory>
#include <vector>

class Forwarder;

class TcpServer {
public:
    TcpServer(
        boost::asio::io_context& ioContext,
        const ProxyConfig& config,
        SharedRuntimeContext& sharedRuntimeContext);
    ~TcpServer();

    void start();
    void stop() noexcept;

private:
    void acceptNextClient();
    void removeClient(Forwarder* client);

    ProxyConfig config_;
    ServerSettings settings_;
    SharedRuntimeContext& sharedRuntimeContext_;
    boost::asio::io_context& ioContext_;
    boost::asio::ip::tcp::acceptor acceptor_;
    boost::asio::strand<boost::asio::io_context::executor_type> strand_;
    std::vector<std::shared_ptr<Forwarder>> clients_;
    bool running_{false};
};
