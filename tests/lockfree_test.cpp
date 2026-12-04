#include "treiber_stack.hpp"
#include <atomic>
#include <cstdint>
#include <iostream>
#include <set>
#include <thread>
#include <vector>

int main() {
    {
        TreiberStack<std::uint64_t> stack;
        constexpr int THREADS = 8;
        constexpr int PER = 20000;

        std::vector<std::thread> producers;
        for (int t = 0; t < THREADS; ++t)
            producers.emplace_back([&, t] {
                for (int i = 0; i < PER; ++i)
                    stack.push(std::uint64_t(t) * PER + i);
            });
        for (auto& th : producers) th.join();

        std::vector<std::uint64_t> got;
        std::uint64_t v;
        while (stack.pop(v)) got.push_back(v);

        std::set<std::uint64_t> uniq(got.begin(), got.end());
        bool ok = got.size() == std::size_t(THREADS) * PER && uniq.size() == got.size();
        std::cout << "Фаза 1: снято " << got.size() << ", ожидалось " << THREADS * PER
                  << ", уникальных " << uniq.size() << "\n";
        if (!ok) { std::cout << "FAIL: потери или дубли\n"; return 1; }
    }

    {
        TreiberStack<std::uint64_t> stack;
        std::atomic<bool> done{false};
        std::atomic<long> consumed{0};
        constexpr int PROD = 4, CONS = 4, PER = 50000;

        std::vector<std::thread> prod, cons;
        for (int t = 0; t < PROD; ++t)
            prod.emplace_back([&, t] {
                for (int i = 0; i < PER; ++i) stack.push(std::uint64_t(t) * PER + i);
            });
        for (int c = 0; c < CONS; ++c)
            cons.emplace_back([&] {
                std::uint64_t v;
                for (;;) {
                    if (stack.pop(v)) consumed.fetch_add(1, std::memory_order_relaxed);
                    else if (done.load()) break;
                }
            });
        for (auto& th : prod) th.join();
        done.store(true);
        for (auto& th : cons) th.join();

        bool ok = consumed.load() == long(PROD) * PER;
        std::cout << "Фаза 2: снято " << consumed.load() << ", ожидалось " << PROD * PER << "\n";
        if (!ok) { std::cout << "FAIL: потери при конкурентных push/pop\n"; return 1; }
    }

    std::cout << "OK: lock-free стек без потерь и дублей\n";
    return 0;
}