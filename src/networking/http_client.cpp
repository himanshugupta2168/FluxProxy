#include "networking/http_client.hpp"

#include <boost/asio/bind_executor.hpp>
#include <boost/asio/connect.hpp>
#include <boost/asio/strand.hpp>
#include <boost/beast/core.hpp>
#include <boost/beast/http.hpp>

#include <utility>

HttpClient::HttpClient(boost::asio::io_context& ioContext)
    : ioContext_(ioContext),
      resolver_(ioContext),
      socket_(ioContext) {}

void HttpClient::request(
    boost::beast::http::request<boost::beast::http::string_body> request,
    std::string host,
    std::uint16_t port,
    Callback callback) {
    request_ = std::move(request);
    callback_ = std::move(callback);
    request_.set(boost::beast::http::field::host,
        host + ":" + std::to_string(port));
    request_.set(boost::beast::http::field::connection, "close");

    const auto self = shared_from_this();
    resolver_.async_resolve(
        host,
        std::to_string(port),
        boost::asio::bind_executor(
            boost::asio::make_strand(ioContext_),
            [self](const boost::system::error_code& error,
                boost::asio::ip::tcp::resolver::results_type endpoints) {
                if (error) {
                    self->fail(error);
                    return;
                }

                boost::asio::async_connect(
                    self->socket_,
                    endpoints,
                    boost::asio::bind_executor(
                        boost::asio::make_strand(self->ioContext_),
                        [self](const boost::system::error_code& connectError,
                            const boost::asio::ip::tcp::endpoint&) {
                            if (connectError) {
                                self->fail(connectError);
                                return;
                            }

                            boost::beast::http::async_write(
                                self->socket_,
                                self->request_,
                                boost::asio::bind_executor(
                                    boost::asio::make_strand(self->ioContext_),
                                    [self](const boost::system::error_code& writeError,
                                        std::size_t) {
                                        if (writeError) {
                                            self->fail(writeError);
                                            return;
                                        }

                                        boost::beast::http::async_read(
                                            self->socket_,
                                            self->buffer_,
                                            self->response_,
                                            boost::asio::bind_executor(
                                                boost::asio::make_strand(self->ioContext_),
                                                [self](const boost::system::error_code& readError,
                                                    std::size_t) {
                                                    if (readError) {
                                                        self->fail(readError);
                                                        return;
                                                    }

                                                    auto callback = std::move(self->callback_);
                                                    auto response = std::move(self->response_);
                                                    self->callback_ = {};
                                                    boost::system::error_code success;
                                                    callback(success, std::move(response));
                                                }));
                                    }));
                        }));
            }));
}

void HttpClient::stop() noexcept {
    boost::system::error_code ignored;
    resolver_.cancel();
    socket_.close(ignored);
}

void HttpClient::fail(const boost::system::error_code& error) {
    if (!callback_) {
        return;
    }

    auto callback = std::move(callback_);
    callback_ = {};
    callback(error, {});
}
