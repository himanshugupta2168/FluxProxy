#include <boost/asio/io_context.hpp>

#include "loader/proxy_config.hpp"
#include "networking/tcp_server.hpp"
#include "shared_runtime_context/shared_runtime_context.hpp"
#include "worker_pool/workers_pool.hpp"

class ProxyRuntime {
public:
    explicit ProxyRuntime(const ProxyConfig& config);
    ~ProxyRuntime();

    void start();
    void end() noexcept;

private:
    ProxyConfig config_;
    boost::asio::io_context io_context_;
    SharedRuntimeContext shared_runtime_context_;
    WorkersPool workers_pool_;
    TcpServer tcp_server_;
    bool started_{false};
};