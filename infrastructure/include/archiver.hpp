#pragma once
#include "ports/archiver.hpp"
#include "ichat_store.hpp"
#include "history_query.hpp"
#include "thread_pool.hpp"
#include <fstream>
#include <stdexcept>


class Archiver final : public IArchiver {
public:
    Archiver(IChatStore& store, ThreadPool& pool) : store_(store), pool_(pool) {}

    std::future<size_t> archive(const std::string& room, const std::string& path) override {
        IChatStore* s = &store_;
        std::string r = room, p = path;
        return pool_.submit([s, r, p]() -> size_t {
            auto msgs = s->history(r, HistoryQuery{});
            std::ofstream out(p);
            if (!out) throw std::runtime_error("Не удалось открыть файл: " + p);
            for (const auto& m : msgs)
                out << m.author() << ": " << m.render() << "\n";
            return msgs.size();
        });
    }

private:
    IChatStore& store_;
    ThreadPool& pool_;
};