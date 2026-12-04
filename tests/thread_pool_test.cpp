#include "thread_pool.hpp"
#include <atomic>
#include <iostream>
#include <vector>

int main() {

    {
        ThreadPool pool(4);
        std::atomic<int> counter{0};
        std::vector<std::future<void>> futs;
        for (int i = 0; i < 1000; ++i)
            futs.push_back(pool.submit([&] { counter.fetch_add(1); }));
        for (auto& f : futs) f.get();
        if (counter.load() != 1000) { std::cout << "FAIL: счётчик " << counter << "\n"; return 1; }
        std::cout << "OK: 1000 задач выполнено, счётчик=1000\n";
    }

    {
        ThreadPool pool(2);
        auto f = pool.submit([] { return 21 * 2; });
        if (f.get() != 42) { std::cout << "FAIL: значение\n"; return 1; }
        std::cout << "OK: future вернул 42\n";
    }

    {
        auto pool = std::make_unique<ThreadPool>(4);
        std::atomic<int> counter{0};
        for (int i = 0; i < 500; ++i)
            pool->submit([&] { counter.fetch_add(1); });
        pool->shutdown();   // должен дождаться всех 500
        if (counter.load() != 500) { std::cout << "FAIL: после shutdown счётчик " << counter << "\n"; return 1; }
        std::cout << "OK: shutdown дослал очередь, счётчик=500\n";

        bool threw = false;
        try { pool->submit([] {}); } catch (const std::runtime_error&) { threw = true; }
        if (!threw) { std::cout << "FAIL: submit после shutdown не бросил\n"; return 1; }
        std::cout << "OK: submit после shutdown бросает исключение\n";
    }

    std::cout << "ВСЕ ТЕСТЫ ПУЛА ПРОШЛИ\n";
    return 0;
}