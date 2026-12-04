#pragma once
#include "ichat_store.hpp"
#include "ports/clock.hpp"
#include "ports/event_publisher.hpp"
#include "metrics.hpp"
#include "user.hpp"
#include <atomic>
#include <chrono>
#include <condition_variable>
#include <map>
#include <mutex>
#include <set>
#include <string>
#include <thread>

class SessionReaper {
public:
    SessionReaper(IChatStore& store, IClock& clock, IEventPublisher& events,
                  std::chrono::milliseconds interval = std::chrono::milliseconds(500),
                  std::chrono::milliseconds timeout  = std::chrono::milliseconds(5000),
                  Metrics* metrics = nullptr);
    ~SessionReaper();

    SessionReaper(const SessionReaper&) = delete;
    SessionReaper& operator=(const SessionReaper&) = delete;

    void join(const std::string& nick, const std::string& room, UserPtr user);
    void touch(const std::string& nick);
    void wake();
    void sweep();
    void stop();

    size_t active_sessions() const;
    size_t reaped_total() const;
    bool has_session(const std::string& nick) const;

private:
    void run(std::stop_token st);

    struct Session {
        IClock::time_point last_active;
        std::set<std::string> rooms;
        UserPtr user;
    };

    IChatStore& store_;
    IClock& clock_;
    IEventPublisher& events_;
    std::chrono::milliseconds interval_;
    std::chrono::milliseconds timeout_;
    Metrics* metrics_ = nullptr;

    mutable std::mutex m_;
    std::condition_variable_any cv_;
    std::map<std::string, Session> sessions_;
    bool wake_ = false;

    std::mutex sweep_mutex_;
    std::atomic<size_t> reaped_{0};
    std::jthread worker_;
};