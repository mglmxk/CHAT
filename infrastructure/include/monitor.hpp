#pragma once
#include <mutex>
#include <type_traits>
#include <utility>

template<class T>
class alignas(64) Monitor  {
public:
    Monitor() = default;
    template<class... Args>
    explicit Monitor(Args&&... args) : obj_(std::forward<Args>(args)...) {}

    Monitor(const Monitor&) = delete;
    Monitor& operator=(const Monitor&) = delete;

    template<class F>
    auto with(F&& f) -> std::invoke_result_t<F, T&> {
        std::lock_guard lk(mutex_);
        return std::forward<F>(f)(obj_);
    }
    template<class F>
    auto with(F&& f) const -> std::invoke_result_t<F, const T&> {
        std::lock_guard lk(mutex_);
        return std::forward<F>(f)(obj_);
    }

    std::mutex& mutex() const { return mutex_; }
    T& guarded() { return obj_; }               
    const T& guarded() const { return obj_; }

private:
    T obj_;
    mutable std::mutex mutex_;
};