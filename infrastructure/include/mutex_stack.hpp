#pragma once
#include <mutex>
#include <vector>
#include <utility>

template<class T>
class MutexStack {
public:
    void push(T v) {
        std::lock_guard lk(m_);
        data_.push_back(std::move(v));
    }
    bool pop(T& out) {
        std::lock_guard lk(m_);
        if (data_.empty()) return false;
        out = std::move(data_.back());
        data_.pop_back();
        return true;
    }
private:
    std::mutex m_;
    std::vector<T> data_;
};