#include "networking/forwarder.hpp"

#include <boost/asio/bind_executor.hpp>
#include <boost/beast/core.hpp>
#include <boost/beast/http.hpp>

#include <memory>
#include <string>
#include <utility>

#include "networking/http_client.hpp"

namespace {

bool routeMatches(const std::string& target, const std::string& path) {
    if (path == "/") {
        return true;
    }
    return target == path || target.starts_with(path + "/") ||
        target.starts_with(path + "?");
}

} // namespace

class Forwarder::Impl {
public:
    Impl(
        Forwarder& owner,
        boost::asio::io_context& ioContext,
        boost::asio::ip::tcp::socket socket,
        boost::asio::strand<boost::asio::io_context::executor_type> strand,
        const ProxyConfig& config,
        SharedRuntimeContext& sharedRuntimeContext,
        OnClose onClose)
        : owner_(owner),
          socket_(std::move(socket)),
          strand_(std::move(strand)),
          config_(config),
          sharedRuntimeContext_(sharedRuntimeContext),
          onClose_(std::move(onClose)),
          httpClient_(std::make_shared<HttpClient>(ioContext)) {}

    void start() {
        readRequest();
    }

    void stop() noexcept {
        if (closed_) {
            return;
        }
        closed_ = true;
        httpClient_->stop();
        boost::system::error_code ignored;
        socket_.close(ignored);
    }

private:
    void readRequest() {
        const auto self = owner_.shared_from_this();
        boost::beast::http::async_read(
            socket_,
            buffer_,
            request_,
            boost::asio::bind_executor(
                strand_,
                [self](const boost::system::error_code& error, std::size_t) {
                    if (error) {
                        self->impl_->close();
                        return;
                    }
                    self->impl_->forwardRequest();
                }));
    }

    void forwardRequest() {
        const std::string& target = request_.target();
        const RouteConfig* route = nullptr;
        for (const auto& candidate : config_.routes) {
            if (routeMatches(target, candidate.path)) {
                route = &candidate;
                break;
            }
        }

        if (route == nullptr) {
            sendResponse(makeErrorResponse(
                boost::beast::http::status::not_found,
                "No route matches this request"));
            return;
        }

        const UpstreamConfig* upstream = nullptr;
        for (const auto& candidate : config_.upstreams) {
            if (candidate.name == route->upstream) {
                upstream = &candidate;
                break;
            }
        }
        if (upstream == nullptr || upstream->servers.empty()) {
            sendResponse(makeErrorResponse(
                boost::beast::http::status::bad_gateway,
                "The configured upstream is unavailable"));
            return;
        }

        const auto selection = sharedRuntimeContext_.selectServer(*upstream);
        // Retain least-connections accounting until the asynchronous upstream request completes.
        const auto selectionLease = selection.lease;
        const auto self = owner_.shared_from_this();
        httpClient_->request(
            std::move(request_),
            selection.server->host,
            selection.server->port,
            [self, selectionLease](const boost::system::error_code& error,
                boost::beast::http::response<boost::beast::http::string_body> response) {
                static_cast<void>(selectionLease);
                if (error) {
                    self->impl_->sendResponse(self->impl_->makeErrorResponse(
                        boost::beast::http::status::bad_gateway,
                        "Upstream connection failed: " + error.message()));
                    return;
                }
                self->impl_->sendResponse(std::move(response));
            });
    }

    boost::beast::http::response<boost::beast::http::string_body>
    makeErrorResponse(boost::beast::http::status status, std::string message) {
        boost::beast::http::response<boost::beast::http::string_body> response{
            status, 11};
        response.set(boost::beast::http::field::server, "FluxProxy");
        response.set(boost::beast::http::field::content_type, "text/plain");
        response.keep_alive(false);
        response.body() = std::move(message);
        response.prepare_payload();
        return response;
    }

    void sendResponse(
        boost::beast::http::response<boost::beast::http::string_body> response) {
        const auto self = owner_.shared_from_this();
        const auto responsePtr =
            std::make_shared<boost::beast::http::response<
                boost::beast::http::string_body>>(std::move(response));
        boost::beast::http::async_write(
            socket_,
            *responsePtr,
            boost::asio::bind_executor(
                strand_,
                [self, responsePtr](const boost::system::error_code&, std::size_t) {
                    self->impl_->close();
                }));
    }

    void close() {
        if (closed_) {
            return;
        }
        closed_ = true;
        httpClient_->stop();
        boost::system::error_code ignored;
        socket_.close(ignored);
        onClose_(&owner_);
    }

    Forwarder& owner_;
    boost::asio::ip::tcp::socket socket_;
    boost::asio::strand<boost::asio::io_context::executor_type> strand_;
    const ProxyConfig& config_;
    SharedRuntimeContext& sharedRuntimeContext_;
    OnClose onClose_;
    std::shared_ptr<HttpClient> httpClient_;
    boost::beast::flat_buffer buffer_;
    boost::beast::http::request<boost::beast::http::string_body> request_;
    bool closed_{false};
};

Forwarder::Forwarder(
    boost::asio::io_context& ioContext,
    boost::asio::ip::tcp::socket socket,
    boost::asio::strand<boost::asio::io_context::executor_type> strand,
    const ProxyConfig& config,
    SharedRuntimeContext& sharedRuntimeContext,
    OnClose onClose)
    : impl_(std::make_unique<Impl>(
          *this,
          ioContext,
          std::move(socket),
          std::move(strand),
          config,
          sharedRuntimeContext,
          std::move(onClose))) {}

Forwarder::~Forwarder() = default;

void Forwarder::start() {
    impl_->start();
}

void Forwarder::stop() noexcept {
    impl_->stop();
}
