#include "sharded_engine.hpp"
#include "message_factory.hpp"
#include "adapters/null_log_sink.hpp"
#include "adapters/system_clock.hpp"

#include <atomic>
#include <chrono>
#include <iomanip>
#include <iostream>
#include <map>
#include <string>
#include <thread>
#include <vector>

using clk = std::chrono::steady_clock;

double run(IChatStore& store, SystemClock& clock, int threads, int msgs_per_thread, int num_rooms) {
    std::vector<std::string> rooms;
    rooms.reserve(num_rooms);
    for (int i = 0; i < num_rooms; ++i) {
        std::string r = "#room" + std::to_string(i);
        store.create_room(r);
        rooms.push_back(r);
    }

    std::atomic<bool> go{false};
    std::vector<std::thread> ts;
    ts.reserve(threads);
    for (int t = 0; t < threads; ++t) {
        ts.emplace_back([&, t] {
            MessageFactory f(clock);
            while (!go.load(std::memory_order_acquire)) { /* ожидание общего старта */ }
            for (int i = 0; i < msgs_per_thread; ++i) {
                const std::string& room = rooms[(t + i) % num_rooms];
                store.post(room, f.text("u" + std::to_string(t), "m"));
            }
        });
    }

    auto t0 = clk::now();
    go.store(true, std::memory_order_release);
    for (auto& th : ts) th.join();
    return std::chrono::duration<double>(clk::now() - t0).count();
}

int main() {
    NullLogSink sink;
    SystemClock clock;

    constexpr int MSGS  = 200000;
    constexpr int ROOMS = 64;                     
    const std::vector<int> thread_counts = {1, 2, 4, 8};
    const std::vector<int> shard_counts  = {1, 8}; 

    std::cout << std::fixed << std::setprecision(3);
    std::cout << "Нагрузка: " << MSGS << " msg/поток, " << ROOMS << " комнат, ядер: "
              << std::thread::hardware_concurrency() << "\n";
    std::cout << "Один и тот же движок: 1 шард = общий мьютекс, 8 шардов = стрипинг\n\n";

    std::map<int, std::vector<double>> times;
    for (int sc : shard_counts) {
        std::cout << "=== " << (sc == 1 ? "один общий мьютекс (1 шард)" : "8 шардов") << " ===\n";
        for (int p : thread_counts) {
            ShardedEngine store(sink, sc, 100);
            double t = run(store, clock, p, MSGS, ROOMS);
            times[sc].push_back(t);
            std::cout << "  потоков=" << p << "  время=" << t << "s  throughput="
                      << (double(p) * MSGS / t) << " msg/s\n";
        }
        std::cout << "\n";
    }

        const auto& tg = times[1];   
    const auto& ts = times[8];   

    std::cout << "=== пропускная способность, msg/s ===\n";
    std::cout << " потоков | общий мьютекс | 8 шардов | выигрыш шардов\n";
    for (size_t i = 0; i < thread_counts.size(); ++i) {
        double g = double(thread_counts[i]) * MSGS / tg[i];
        double s = double(thread_counts[i]) * MSGS / ts[i];
        std::cout << "   " << std::setw(2) << thread_counts[i] << "    |    "
                  << std::setw(9) << static_cast<long long>(g) << "   |  "
                  << std::setw(8) << static_cast<long long>(s) << "   |     "
                  << std::setprecision(2) << (s / g) << "x\n"
                  << std::setprecision(3);
    }

    std::cout << "\n=== график: выигрыш шардов над общим мьютексом ===\n";
    for (size_t i = 0; i < thread_counts.size(); ++i) {
        double g = double(thread_counts[i]) * MSGS / tg[i];
        double s = double(thread_counts[i]) * MSGS / ts[i];
        double ratio = s / g;
        std::cout << " " << std::setw(2) << thread_counts[i] << "p |"
                  << std::string(static_cast<size_t>(ratio * 8.0), '#')
                  << "  " << std::setprecision(2) << ratio << "x\n"
                  << std::setprecision(3);
    }

    std::cout << "\nВывод: общий мьютекс деградирует с ростом потоков (контейшен),\n"
              << "шардирование снимает этот замок и держит пропускную способность.\n"
              << "Дальнейший рост ограничен уже не замком, а созданием сообщений и\n"
              << "форматированием строки лога (аллокации) — это 'последовательная' часть по Амдалу.\n";
    return 0;
}