#include "sharded_engine.hpp"
#include <algorithm>
#include <functional>

ShardedEngine::ShardedEngine(ILogSink& sink, size_t shard_count, size_t room_capacity, Metrics* metrics)
    : sink_(sink), room_capacity_(room_capacity),
      shards_(shard_count == 0 ? 1 : shard_count), metrics_(metrics) {}

size_t ShardedEngine::shard_index(const std::string& room) const {
    return std::hash<std::string>{}(room) % shards_.size();
}

void ShardedEngine::create_room(const std::string& name) {
    shards_[shard_index(name)].with([&](RoomMap& rooms) {
        if (rooms.contains(name)) throw ChatError("Room already exists: '" + name + "'");
        rooms.emplace(name, RoomState(room_capacity_));
    });
    if (metrics_) metrics_->room_created();   
}

bool ShardedEngine::room_exists(const std::string& name) const {
    return shards_[shard_index(name)].with([&](const RoomMap& rooms) {
        return rooms.contains(name);
    });
}

size_t ShardedEngine::room_count() const {
    size_t total = 0;
    for (const auto& sh : shards_)
        total += sh.with([](const RoomMap& rooms) { return rooms.size(); });
    return total;
}

std::vector<std::string> ShardedEngine::room_names() const {
    std::vector<std::string> out;
    for (const auto& sh : shards_) {
        sh.with([&](const RoomMap& rooms) {
            for (const auto& [name, _] : rooms) out.push_back(name);
        });
    }
    std::sort(out.begin(), out.end());
    return out;
}

void ShardedEngine::post(const std::string& room, Message msg) {
    std::string line = "[" + room + "] " + msg.author() + ": " + msg.render();
    shards_[shard_index(room)].with([&](RoomMap& rooms) {
        auto it = rooms.find(room);
        if (it == rooms.end()) throw UnknownRoomError(room);
        it->second.post(std::move(msg));
    });
    sink_.append(line);                       
    if (metrics_) metrics_->message_delivered();
}

void ShardedEngine::multi_post(const std::vector<std::string>& rooms, const Message& msg) {
    for (const auto& r : rooms)
        if (!room_exists(r)) throw UnknownRoomError(r);

    std::vector<size_t> idx;
    idx.reserve(rooms.size());
    for (const auto& r : rooms) idx.push_back(shard_index(r));
    std::sort(idx.begin(), idx.end());
    idx.erase(std::unique(idx.begin(), idx.end()), idx.end());

    std::vector<std::unique_lock<std::mutex>> locks;
    locks.reserve(idx.size());
    for (auto i : idx) locks.emplace_back(shards_[i].mutex());

    std::vector<std::string> done;
    try {
        for (const auto& r : rooms) {
            auto& rooms_map = shards_[shard_index(r)].guarded();
            rooms_map.find(r)->second.post(msg.clone());
            done.push_back(r);
        }
    } catch (...) {
        for (const auto& r : done) {
            auto& rooms_map = shards_[shard_index(r)].guarded();
            rooms_map.find(r)->second.rollback();
        }
        throw;
    }
    if (metrics_)
        for (size_t k = 0; k < rooms.size(); ++k) metrics_->message_delivered();
}

void ShardedEngine::multi_post_naive(const std::vector<std::string>& rooms, const Message& msg) {
    std::vector<std::unique_lock<std::mutex>> locks;
    for (const auto& r : rooms)
        locks.emplace_back(shards_[shard_index(r)].mutex());
    for (const auto& r : rooms) {
        auto& rooms_map = shards_[shard_index(r)].guarded();
        auto it = rooms_map.find(r);
        if (it != rooms_map.end()) it->second.post(msg.clone());
    }
}

void ShardedEngine::react(const std::string& room, size_t index, const std::string& emoji) {
    shards_[shard_index(room)].with([&](RoomMap& rooms) {
        auto it = rooms.find(room);
        if (it == rooms.end()) throw UnknownRoomError(room);
        it->second.react(index, emoji);
    });
}

std::vector<Message> ShardedEngine::history(const std::string& room, const HistoryQuery& q) const {
    return shards_[shard_index(room)].with([&](const RoomMap& rooms) {
        auto it = rooms.find(room);
        if (it == rooms.end()) throw UnknownRoomError(room);
        return it->second.history(q);
    });
}

void ShardedEngine::add_participant(const std::string& room, UserPtr user) {
    shards_[shard_index(room)].with([&](RoomMap& rooms) {
        auto it = rooms.find(room);
        if (it == rooms.end()) throw UnknownRoomError(room);
        it->second.add_participant(std::move(user));
    });
}

void ShardedEngine::cleanup_participants(const std::string& room) {
    shards_[shard_index(room)].with([&](RoomMap& rooms) {
        auto it = rooms.find(room);
        if (it == rooms.end()) throw UnknownRoomError(room);
        it->second.cleanup_participants();
    });
}

size_t ShardedEngine::active_participants(const std::string& room) const {
    return shards_[shard_index(room)].with([&](const RoomMap& rooms) {
        auto it = rooms.find(room);
        if (it == rooms.end()) throw UnknownRoomError(room);
        return it->second.active_participants();
    });
}

std::vector<std::string> ShardedEngine::nicks_by_length(const std::string& room) const {
    return shards_[shard_index(room)].with([&](const RoomMap& rooms) {
        auto it = rooms.find(room);
        if (it == rooms.end()) throw UnknownRoomError(room);
        return it->second.nicks_by_length();
    });
}

void ShardedEngine::for_each_room(const std::function<void(const std::string&, size_t&)>& fn) const {
    for (const auto& sh : shards_) {
        sh.with([&](const RoomMap& rooms) {
            for (const auto& [name, room] : rooms) {
                size_t n = room.message_count();
                fn(name, n);
            }
        });
    }
}