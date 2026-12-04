#include "sharded_engine.hpp"
#include "adapters/null_log_sink.hpp"
#include "message_factory.hpp"
#include "adapters/fake_clock.hpp"
#include <thread>
#include <vector>
#include <future>
#include <iostream>
#include <string>

int main() {
    NullLogSink sink;
    ShardedEngine engine(sink, 8, 100);

    std::vector<std::string> rooms = {"#r0", "#r1", "#r2", "#r3"};
    for (auto& r : rooms) engine.create_room(r);

    std::string s1 = "#s1", s2 = "#s2";
    bool found = false;
    for (int i = 0; i < 20000 && !found; ++i) {
        s2 = "#s2_" + std::to_string(i);
        if (engine.shard_index(s1) == engine.shard_index(s2)) found = true;
    }
    if (found) {
        engine.create_room(s1);
        engine.create_room(s2);
        FakeClock c0; MessageFactory f0(c0);
        engine.multi_post({s1, s2}, f0.text("Никита", "один шард")); 
        std::cout << "OK: два комнаты в одном шарде прошли без самоблокировки\n";
    } else {
        std::cout << "WARN: не нашёл две комнаты в одном шарде, кейс пропущен\n";
    }

    FakeClock clock;
    MessageFactory factory(clock);
    auto msg = factory.text("Никита", "нагрузка");

    constexpr int THREADS = 8;
    constexpr int ITERS = 3200;

    auto fut = std::async(std::launch::async, [&] {
        std::vector<std::thread> ts;
        for (int t = 0; t < THREADS; ++t) {
            ts.emplace_back([&, t] {
                for (int i = 0; i < ITERS; ++i) {
                    if (t % 2 == 0)
                        engine.multi_post({rooms[0], rooms[1], rooms[2]}, msg);
                    else
                        engine.multi_post({rooms[2], rooms[1], rooms[0]}, msg); 
                    engine.post(rooms[t % rooms.size()], msg.clone());
                }
            });
        }
        for (auto& th : ts) th.join();
    });

    if (fut.wait_for(std::chrono::seconds(60)) == std::future_status::timeout) {
        std::cout << "FAIL: подозрение на дедлок (таймаут 60с)\n";
        return 1;
    }

    bool ok = true;
    engine.for_each_room([&](const std::string& name, size_t& n) {
        if (n > 100) { ok = false; std::cout << "  переполнение в " << name << ": " << n << "\n"; }
    });
    std::cout << (ok ? "OK: потоки завершились, состояние согласовано, дедлока нет\n"
                     : "FAIL: состояние рассогласовано\n");
    return ok ? 0 : 1;
}