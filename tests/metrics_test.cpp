#include "sharded_engine.hpp"
#include "metrics.hpp"
#include "message_factory.hpp"
#include "adapters/null_log_sink.hpp"
#include "adapters/system_clock.hpp"
#include <atomic>
#include <iostream>
#include <string>
#include <thread>
#include <vector>

int main() {
    NullLogSink sink;
    SystemClock clock;
    Metrics metrics;
    ShardedEngine store(sink, 8, 100, &metrics);

    constexpr int THREADS = 8;
    constexpr int MSGS = 20000;
    constexpr int ROOMS = 16;
    for (int i = 0; i < ROOMS; ++i) store.create_room("#r" + std::to_string(i));

    std::atomic<bool> go{false};
    std::vector<std::thread> ts;
    for (int t = 0; t < THREADS; ++t) {
        ts.emplace_back([&, t] {
            MessageFactory f(clock);
            while (!go.load(std::memory_order_acquire)) {}
            for (int i = 0; i < MSGS; ++i)
                store.post("#r" + std::to_string((t + i) % ROOMS), f.text("u", "m"));
        });
    }
    go.store(true, std::memory_order_release);
    for (auto& th : ts) th.join();

    std::uint64_t expected = std::uint64_t(THREADS) * MSGS;
    std::cout << "Доставлено: " << metrics.delivered() << ", ожидалось: " << expected << "\n";
    std::cout << "Создано комнат: " << metrics.rooms() << " (ожидалось " << ROOMS << ")\n";

    bool ok = metrics.delivered() == expected && metrics.rooms() == ROOMS;
    std::cout << (ok ? "OK: счётчики точны под нагрузкой 8 потоков\n" : "FAIL: потерянные обновления\n");
    return ok ? 0 : 1;
}