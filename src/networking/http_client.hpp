#pragma once

#include <boost/asio/io_context.hpp>
#include <boost/asio/ip/tcp.hpp>
#include <boost/beast/http.hpp>
#include <boost/beast/core/flat_buffer.hpp>

#include <functional>
#include <memory>
#include <string>
#include <cstdint>

class HttpClient : public std::enable_shared_from_this<HttpClient> {
public:
    using Callback = std::function<void(
        boost::system::error_code,
        boost::beast::http::response<boost::beast::http::string_body>)>;

    explicit HttpClient(boost::asio::io_context& ioContext);

    void request(
        boost::beast::http::request<boost::beast::http::string_body> request,
        std::string host,
        std::uint16_t port,
        Callback callback);

    void stop() noexcept;

private:
    void fail(const boost::system::error_code& error);

    boost::asio::io_context& ioContext_;
    boost::asio::ip::tcp::resolver resolver_;
    boost::asio::ip::tcp::socket socket_;
    boost::beast::flat_buffer buffer_;
    boost::beast::http::request<boost::beast::http::string_body> request_;
    boost::beast::http::response<boost::beast::http::string_body> response_;
    Callback callback_;
};
