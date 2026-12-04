#pragma once
#include <atomic>
#include <cstddef>
#include <memory>
#include <vector>

struct ServerConfig {
    std::size_t max_message_size = 4096;
    int inactivity_timeout_ms = 5000;
    std::size_t room_limit = 1000;
    std::size_t generation = 0;  
};


class ConfigStore {
public:
    ConfigStore() {
        auto cfg = std::make_unique<ServerConfig>();
        current_.store(cfg.get(), std::memory_order_release);
        owned_.push_back(std::move(cfg));
    }

    const ServerConfig* load(std::memory_order order = std::memory_order_acquire) const {
        return current_.load(order);
    }

    void publish(std::unique_ptr<ServerConfig> cfg,
                 std::memory_order order = std::memory_order_release) {
        current_.store(cfg.get(), order);   // публикация указателя
        owned_.push_back(std::move(cfg));   // владение (писатель один)
    }

private:
    std::atomic<ServerConfig*> current_{nullptr};
    std::vector<std::unique_ptr<ServerConfig>> owned_;
};