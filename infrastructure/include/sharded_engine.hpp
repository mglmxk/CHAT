#pragma once
#include "ichat_store.hpp"
#include "ports/log_sink.hpp"
#include "room_state.hpp"
#include "monitor.hpp"
#include "metrics.hpp"
#include "chat_errors.hpp"
#include <map>
#include <mutex>
#include <vector>
#include <string>
#include <cstddef>

class ShardedEngine final : public IChatStore {
public:
    explicit ShardedEngine(ILogSink& sink, size_t shard_count = 8,
                           size_t room_capacity = 100, Metrics* metrics = nullptr);

    void create_room(const std::string& name) override;
    bool room_exists(const std::string& name) const override;
    std::vector<std::string> room_names() const override;
    size_t room_count() const override;

    void post(const std::string& room, Message msg) override;
    void multi_post(const std::vector<std::string>& rooms, const Message& msg) override;
    void react(const std::string& room, size_t index, const std::string& emoji) override;
    std::vector<Message> history(const std::string& room, const HistoryQuery& q) const override;

    void add_participant(const std::string& room, UserPtr user) override;
    void cleanup_participants(const std::string& room) override;
    size_t active_participants(const std::string& room) const override;
    std::vector<std::string> nicks_by_length(const std::string& room) const override;

    void for_each_room(const std::function<void(const std::string&, size_t&)>& fn) const override;

    size_t shard_count() const { return shards_.size(); }
    size_t shard_index(const std::string& room) const;

    std::unique_lock<std::mutex> lock_room_shard(const std::string& room) {
        return std::unique_lock<std::mutex>(shards_[shard_index(room)].mutex());
    }
    void multi_post_naive(const std::vector<std::string>& rooms, const Message& msg);

private:
    using RoomMap = std::map<std::string, RoomState>;
    using Shard = Monitor<RoomMap>;

    ILogSink& sink_;
    size_t room_capacity_;
    std::vector<Shard> shards_;
    Metrics* metrics_;
};