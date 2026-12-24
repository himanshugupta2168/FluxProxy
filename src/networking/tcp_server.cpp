#include "networking/tcp_server.hpp"

#include <boost/asio/bind_executor.hpp>
#include <boost/asio/error.hpp>
#include <boost/asio/io_context.hpp>
#include <boost/asio/ip/address.hpp>
#include <boost/asio/socket_base.hpp>

#include <iostream>
#include <limits>
#include <memory>
#include <stdexcept>
#include <utility>

#include "networking/forwarder.hpp"

TcpServer::TcpServer(
    boost::asio::io_context& ioContext,
    const ProxyConfig& config,
    SharedRuntimeContext& sharedRuntimeContext)
    : config_(config),
      settings_(config.server_settings),
      sharedRuntimeContext_(sharedRuntimeContext),
      ioContext_(ioContext),
      acceptor_(ioContext),
      strand_(boost::asio::make_strand(ioContext)) {}

TcpServer::~TcpServer() {
    stop();
}

void TcpServer::start() {
    if (running_) {
        throw std::logic_error("TCP server is already running");
    }
    if (settings_.max_connections == 0) {
        throw std::invalid_argument("Maximum TCP connections must be greater than zero");
    }

    const auto address = boost::asio::ip::make_address(settings_.host);
    const boost::asio::ip::tcp::endpoint endpoint(address, settings_.port);

    acceptor_.open(endpoint.protocol());
    acceptor_.set_option(boost::asio::socket_base::reuse_address(true));
    acceptor_.bind(endpoint);

    const auto backlog = settings_.max_connections >
            static_cast<std::size_t>(std::numeric_limits<int>::max())
        ? std::numeric_limits<int>::max()
        : static_cast<int>(settings_.max_connections);
    acceptor_.listen(backlog);

    running_ = true;
    acceptNextClient();
}

void TcpServer::stop() noexcept {
    if (!running_) {
        return;
    }

    running_ = false;
    boost::system::error_code ignored;
    acceptor_.close(ignored);

    for (const auto& client : clients_) {
        client->stop();
    }
    clients_.clear();
}

void TcpServer::acceptNextClient() {
    if (!running_ || clients_.size() >= settings_.max_connections) {
        return;
    }

    acceptor_.async_accept(
        boost::asio::bind_executor(
            strand_,
            [this](const boost::system::error_code& error,
                boost::asio::ip::tcp::socket socket) {
                if (!running_) {
                    return;
                }
                if (error) {
                    if (error != boost::asio::error::operation_aborted) {
                        std::cerr << "TCP accept failed: " << error.message() << '\n';
                        stop();
                    }
                    return;
                }

                auto client = std::make_shared<Forwarder>(
                    ioContext_,
                    std::move(socket),
                    strand_,
                    config_,
                    sharedRuntimeContext_,
                    [this](Forwarder* closedClient) {
                        removeClient(closedClient);
                    });
                clients_.push_back(client);
                client->start();
                acceptNextClient();
            }));
}

void TcpServer::removeClient(Forwarder* client) {
    for (auto item = clients_.begin(); item != clients_.end(); ++item) {
        if (item->get() == client) {
            clients_.erase(item);
            break;
        }
    }
    acceptNextClient();
}
