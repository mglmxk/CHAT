#pragma once
#include <atomic>
#include <utility>

template<class T>
class TreiberStack {
    struct Node {
        T value;
        Node* next = nullptr;         
        Node* alloc_next = nullptr;   
    };

public:
    TreiberStack() = default;
    ~TreiberStack() {
        Node* n = alloc_head_.load(std::memory_order_relaxed);
        while (n) { Node* nx = n->alloc_next; delete n; n = nx; }
    }
    TreiberStack(const TreiberStack&) = delete;
    TreiberStack& operator=(const TreiberStack&) = delete;

    void push(T value) {
        Node* n = new Node{std::move(value), nullptr, nullptr};
        Node* ah = alloc_head_.load(std::memory_order_relaxed);
        do { n->alloc_next = ah; }
        while (!alloc_head_.compare_exchange_weak(ah, n,
                    std::memory_order_relaxed, std::memory_order_relaxed));
        Node* old = head_.load(std::memory_order_relaxed);
        do {
            n->next = old;   
        } while (!head_.compare_exchange_weak(old, n,
                    std::memory_order_release,   
                    std::memory_order_relaxed)); 
    }

    bool pop(T& out) {
        Node* old = head_.load(std::memory_order_acquire);
        while (old) {
            if (head_.compare_exchange_weak(old, old->next,
                    std::memory_order_acquire,   
                    std::memory_order_acquire)) {
                out = std::move(old->value);
                return true;
            }
        }
        return false;   
    }

private:
    std::atomic<Node*> head_{nullptr};
    std::atomic<Node*> alloc_head_{nullptr};
};