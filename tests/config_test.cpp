#include "server_config.hpp"
#include <atomic>
#include <iostream>
#include <thread>
#include <vector>

int main() {
    ConfigStore store;
    std::atomic<bool> stop{false};
    std::atomic<long> torn{0};

    std::thread writer([&] {
        for (int g = 1; g <= 200000; ++g) {
            auto cfg = std::make_unique<ServerConfig>();
            cfg->max_message_size = g;
            cfg->inactivity_timeout_ms = g;
            cfg->room_limit = g;
            cfg->generation = g;
            store.publish(std::move(cfg));   
        }
        stop.store(true);
    });

    std::vector<std::thread> readers;
    for (int r = 0; r < 3; ++r) {
        readers.emplace_back([&] {
            while (!stop.load()) {
                const ServerConfig* c = store.load();   
                if (c && (c->max_message_size != c->generation ||
                          c->inactivity_timeout_ms != static_cast<int>(c->generation) ||
                          c->room_limit != c->generation)) {
                    torn.fetch_add(1, std::memory_order_relaxed);
                }
            }
        });
    }
    writer.join();
    for (auto& t : readers) t.join();

    std::cout << "Рассогласований: " << torn.load() << "\n";
    std::cout << (torn.load() == 0 ? "OK: release/acquire сохраняет целостность конфигурации\n"
                                   : "FAIL: прочитан недостроенный объект\n");
    return torn.load() == 0 ? 0 : 1;
}