#include "session_reaper.hpp"
#include "event_serializer.hpp"
#include <vector>

SessionReaper::SessionReaper(IChatStore& store, IClock& clock, IEventPublisher& events,
                             std::chrono::milliseconds interval, std::chrono::milliseconds timeout,
                             Metrics* metrics)
    : store_(store), clock_(clock), events_(events),
      interval_(interval), timeout_(timeout), metrics_(metrics),
      worker_([this](std::stop_token st) { run(st); }) {}

SessionReaper::~SessionReaper() { stop(); }

void SessionReaper::run(std::stop_token st) {
    while (!st.stop_requested()) {
        {
            std::unique_lock lk(m_);
            cv_.wait_for(lk, st, interval_, [&] { return st.stop_requested() || wake_; });
            wake_ = false;
        }
        if (st.stop_requested()) break;
        sweep();
    }
}

void SessionReaper::sweep() {
    std::unique_lock lk(sweep_mutex_, std::try_to_lock);
    if (!lk.owns_lock()) return;

    auto now = clock_.now();
    std::vector<EventEnvelope> to_publish;
    std::vector<std::string> rooms_to_clean;

    {
        std::lock_guard g(m_);
        for (auto it = sessions_.begin(); it != sessions_.end();) {
            if (now - it->second.last_active > timeout_) {
                for (const auto& room : it->second.rooms) {
                    to_publish.push_back(to_envelope(UserLeft{room, it->first, to_ms(now)}));
                    rooms_to_clean.push_back(room);
                }
                ++reaped_;
                if (metrics_) metrics_->session_reaped();
                it = sessions_.erase(it);
            } else {
                ++it;
            }
        }
    }

    for (const auto& e : to_publish) events_.publish(e);   
    for (const auto& r : rooms_to_clean) {
        try { store_.cleanup_participants(r); } catch (...) {}
    }
}

void SessionReaper::join(const std::string& nick, const std::string& room, UserPtr user) {
    std::lock_guard g(m_);
    auto& s = sessions_[nick];
    s.last_active = clock_.now();
    s.rooms.insert(room);
    if (user) s.user = user;
}

void SessionReaper::touch(const std::string& nick) {
    std::lock_guard g(m_);
    auto it = sessions_.find(nick);
    if (it != sessions_.end()) it->second.last_active = clock_.now();
}

void SessionReaper::wake() {
    { std::lock_guard g(m_); wake_ = true; }
    cv_.notify_all();
}

void SessionReaper::stop() {
    if (worker_.joinable()) {
        worker_.request_stop();
        cv_.notify_all();
        worker_.join();
    }
}

size_t SessionReaper::active_sessions() const {
    std::lock_guard g(m_);
    return sessions_.size();
}
size_t SessionReaper::reaped_total() const { return reaped_.load(); }
bool SessionReaper::has_session(const std::string& nick) const {
    std::lock_guard g(m_);
    return sessions_.contains(nick);
}