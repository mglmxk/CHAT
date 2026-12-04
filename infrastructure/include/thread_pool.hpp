#pragma once
#include <condition_variable>
#include <deque>
#include <functional>
#include <future>
#include <memory>
#include <mutex>
#include <stdexcept>
#include <thread>
#include <type_traits>
#include <vector>

class ThreadPool {
public:
    explicit ThreadPool(size_t n = 0) {
        if (n == 0) {
            n = std::thread::hardware_concurrency();
            if (n == 0) n = 2;
        }
        workers_.reserve(n);
        for (size_t i = 0; i < n; ++i)
            workers_.emplace_back([this](std::stop_token st) { worker(st); });
    }

    ~ThreadPool() { shutdown(); }

    ThreadPool(const ThreadPool&) = delete;
    ThreadPool& operator=(const ThreadPool&) = delete;

    template<class F>
    auto submit(F&& f) -> std::future<std::invoke_result_t<F>> {
        using R = std::invoke_result_t<F>;
        auto task = std::make_shared<std::packaged_task<R()>>(std::forward<F>(f));
        auto fut = task->get_future();
        {
            std::lock_guard lk(m_);
            if (!accepting_) throw std::runtime_error("ThreadPool: пул закрыт, задачи не принимаются");
            queue_.emplace_back([task] { (*task)(); });
        }
        cv_.notify_one();
        return fut;
    }

    void shutdown() {
        {
            std::lock_guard lk(m_);
            if (joined_) return;
            accepting_ = false;
            joined_ = true;
        }
        for (auto& w : workers_) w.request_stop();
        cv_.notify_all();
        for (auto& w : workers_) if (w.joinable()) w.join();
    }

    size_t size() const { return workers_.size(); }

    size_t pending() const {
        std::lock_guard lk(m_);
        return queue_.size();
    }

private:
    void worker(std::stop_token st) {
        while (true) {
            std::function<void()> task;
            {
                std::unique_lock lk(m_);
                cv_.wait(lk, [&] { return st.stop_requested() || !queue_.empty(); });
                if (queue_.empty()) {
                    if (st.stop_requested()) return;   
                    continue;
                }
                task = std::move(queue_.front());
                queue_.pop_front();
            }
            task();   
        }
    }

    std::vector<std::jthread> workers_;        
    std::deque<std::function<void()>> queue_;
    mutable std::mutex m_;
    std::condition_variable cv_;
    bool accepting_ = true;
    bool joined_ = false;
};