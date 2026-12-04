#pragma once
#include <atomic>
#include <cstdint>

class Metrics {
public:
    void message_delivered() noexcept { delivered_.fetch_add(1, std::memory_order_relaxed); }
    void connection_opened() noexcept { connections_.fetch_add(1, std::memory_order_relaxed); }
    void connection_closed() noexcept { connections_.fetch_sub(1, std::memory_order_relaxed); }
    void room_created()      noexcept { rooms_.fetch_add(1, std::memory_order_relaxed); }
    void session_reaped()    noexcept { reaped_.fetch_add(1, std::memory_order_relaxed); }

    std::uint64_t delivered()   const noexcept { return delivered_.load(std::memory_order_relaxed); }
    std::int64_t  connections() const noexcept { return connections_.load(std::memory_order_relaxed); }
    std::uint64_t rooms()       const noexcept { return rooms_.load(std::memory_order_relaxed); }
    std::uint64_t reaped()      const noexcept { return reaped_.load(std::memory_order_relaxed); }

private:
    std::atomic<std::uint64_t> delivered_{0};
    std::atomic<std::int64_t>  connections_{0};
    std::atomic<std::uint64_t> rooms_{0};
    std::atomic<std::uint64_t> reaped_{0};
};