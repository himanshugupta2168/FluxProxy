#include "workers_pool.hpp"

#include <stdexcept>

WorkersPool::~WorkersPool() {
    stop();
}

void WorkersPool::start(boost::asio::io_context& ioContext, std::size_t threadCount) {
    if (ioContext_ != nullptr) {
        throw std::logic_error("Worker pool is already running");
    }
    if (threadCount == 0) {
        throw std::invalid_argument("Worker pool thread count must be greater than zero");
    }

    ioContext_ = &ioContext;

    try {
        threads_.reserve(threadCount);
        for (std::size_t i = 0; i < threadCount; ++i) {
            threads_.emplace_back([&ioContext] {
                ioContext.run();
            });
        }
    } catch (...) {
        stop();
        throw;
    }
}

void WorkersPool::stop() noexcept {
    if (ioContext_ != nullptr) {
        ioContext_->stop();
    }

    for (auto& thread : threads_) {
        if (thread.joinable()) {
            thread.join();
        }
    }
    threads_.clear();
    ioContext_ = nullptr;
}