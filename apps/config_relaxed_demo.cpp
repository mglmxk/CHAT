#include "server_config.hpp"
#include <atomic>
#include <iostream>
#include <thread>
#include <vector>

int main() {
    ConfigStore store;
    std::atomic<bool> stop{false};
    std::atomic<long> torn{0};
    std::atomic<long> reads{0};

    std::thread writer([&] {
        for (int g = 1; g <= 500000; ++g) {
            auto cfg = std::make_unique<ServerConfig>();
            cfg->max_message_size = g;
            cfg->inactivity_timeout_ms = g;
            cfg->room_limit = g;
            cfg->generation = g;
            store.publish(std::move(cfg), std::memory_order_relaxed);
        }
        stop.store(true);
    });

    std::vector<std::thread> readers;
    for (int r = 0; r < 3; ++r) {
        readers.emplace_back([&] {
            while (!stop.load()) {
                const ServerConfig* c = store.load(std::memory_order_relaxed);
                if (c) {
                    reads.fetch_add(1, std::memory_order_relaxed);
                    if (c->max_message_size != c->generation ||
                        c->inactivity_timeout_ms != static_cast<int>(c->generation) ||
                        c->room_limit != c->generation) {
                        torn.fetch_add(1, std::memory_order_relaxed);
                    }
                }
            }
        });
    }
    writer.join();
    for (auto& t : readers) t.join();

    std::cout << "Чтений: " << reads.load() << ", рассогласований: " << torn.load() << "\n";
    if (torn.load() > 0) {
        std::cout << "Поймали чтение недостроенного объекта ДАЖЕ на x86.\n"
                  << "Причина — КОМПИЛЯТОРНЫЕ перестановки: relaxed разрешает компилятору\n"
                  << "перенести запись полей после публикации указателя. x86 TSO прячет\n"
                  << "только ПРОЦЕССОРНЫЕ перестановки, но не компиляторные.\n"
                  << "release/acquire запрещают и те, и другие (см. config_test = 0).\n";
    } else {
        std::cout << "В этом прогоне рассогласований нет (компилятор не переставил).\n"
                  << "Это не гарантия: relaxed её не даёт. На ARM/POWER проявилось бы чаще.\n";
    }
    return 0;
}