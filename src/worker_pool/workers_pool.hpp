#pragma once

#include <boost/asio/io_context.hpp>

#include <cstddef>
#include <thread>
#include <vector>

class WorkersPool {
public:
    WorkersPool() = default;
    ~WorkersPool();

    void start(boost::asio::io_context& ioContext, std::size_t threadCount);
    void stop() noexcept;

private:
    boost::asio::io_context* ioContext_{nullptr};
    std::vector<std::thread> threads_;
};