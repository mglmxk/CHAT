#include "spin_lock.hpp"
#include <atomic>
#include <chrono>
#include <iomanip>
#include <iostream>
#include <mutex>
#include <thread>
#include <vector>

using clk = std::chrono::steady_clock;

template<class Lock>
double run(int threads, int iters, int work) {
    Lock lock;
    long long counter = 0;   
    std::atomic<bool> go{false};
    std::vector<std::thread> ts;
    ts.reserve(threads);
    for (int t = 0; t < threads; ++t)
        ts.emplace_back([&] {
            while (!go.load(std::memory_order_acquire)) {}
            for (int i = 0; i < iters; ++i) {
                std::lock_guard<Lock> g(lock);
                counter++;
                for (int w = 0; w < work; ++w) counter += (w & 1);  
            }
        });
    auto t0 = clk::now();
    go.store(true, std::memory_order_release);
    for (auto& th : ts) th.join();
    return std::chrono::duration<double>(clk::now() - t0).count();
}

int main() {
    constexpr int ITERS = 200000;
    std::cout << std::fixed << std::setprecision(3);
    std::cout << "Итераций на поток: " << ITERS << "\n\n";
    std::cout << " потоков | длина КС | mutex, s | spin, s | выигрыш spin\n";

    for (int threads : {4, 8}) {
        for (int work : {0, 2000}) {
            double m = run<std::mutex>(threads, ITERS, work);
            double s = run<SpinLock>(threads, ITERS, work);
            std::cout << "   " << std::setw(2) << threads << "    |  " << std::setw(5) << work
                      << "   |  " << std::setw(6) << m << "  | " << std::setw(6) << s
                      << "  |   " << std::setprecision(2) << (m / s) << "x\n"
                      << std::setprecision(3);
        }
    }

    std::cout << "\nПравило (по нашим числам): решает и длина КС, и оверсубскрипция.\n"
              << "- Короткая КС: быстрый путь мьютекса дёшев (CAS без syscall), спин\n"
              << "  дёргает кэш-линию и проигрывает.\n"
              << "- Длинная КС, потоков <= ядер: спин выигрывает — держатель замка\n"
              << "  работает на другом ядре и скоро отпустит, syscall не нужен.\n"
              << "- Длинная КС, потоков > ядер: спин катастрофически проигрывает —\n"
              << "  спиннеры занимают ядра и не дают держателю замка работать.\n"
              << "Вывод: спин уместен на коротких КС без оверсубскрипции; иначе мьютекс.\n";
    return 0;
}