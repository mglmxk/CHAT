#include "treiber_stack.hpp"
#include "mutex_stack.hpp"
#include <atomic>
#include <chrono>
#include <cstdint>
#include <iomanip>
#include <iostream>
#include <thread>
#include <vector>

using clk = std::chrono::steady_clock;

template<class Stack>
double run(int threads, int per_thread) {
    Stack s;
    std::atomic<bool> go{false};
    std::vector<std::thread> ts;
    ts.reserve(threads);
    for (int t = 0; t < threads; ++t)
        ts.emplace_back([&, t] {
            while (!go.load(std::memory_order_acquire)) {}
            for (int i = 0; i < per_thread; ++i)
                s.push(std::uint64_t(t) * per_thread + i);
        });
    auto t0 = clk::now();
    go.store(true, std::memory_order_release);
    for (auto& th : ts) th.join();
    return std::chrono::duration<double>(clk::now() - t0).count();
}

int main() {
    constexpr int PER = 200000;
    const std::vector<int> tc = {2, 4, 8};

    std::cout << std::fixed << std::setprecision(3);
    std::cout << "Push-нагрузка (исходящая очередь): " << PER << " сообщений на поток\n\n";
    std::cout << " потоков | mutex, msg/s | lock-free, msg/s | lock-free/mutex\n";

    for (int p : tc) {
        double tm = run<MutexStack<std::uint64_t>>(p, PER);
        double tl = run<TreiberStack<std::uint64_t>>(p, PER);
        double rm = double(p) * PER / tm;
        double rl = double(p) * PER / tl;
        std::cout << "   " << std::setw(2) << p << "    |  " << std::setw(11) << static_cast<long long>(rm)
                  << "   |   " << std::setw(11) << static_cast<long long>(rl) << "   |    "
                  << std::setprecision(2) << (rl / rm) << "x\n" << std::setprecision(3);
    }

    std::cout << "\nЕсли lock-free медленнее — это частый и правильный результат на малом\n"
              << "числе потоков: CAS-ретраи под контейшеном за одну кэш-линию head плюс\n"
              << "аллокация узла на каждый push дороже, чем короткий захват мьютекса.\n"
              << "Lock-free выигрывает там, где важно отсутствие блокировок (приоритеты,\n"
              << "вытеснение, много потребителей), а не голая пропускная способность.\n";
    return 0;
}