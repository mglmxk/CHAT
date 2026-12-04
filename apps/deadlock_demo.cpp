#include "sharded_engine.hpp"
#include "adapters/null_log_sink.hpp"
#include <thread>
#include <future>
#include <iostream>

int main() {
    NullLogSink sink;
    ShardedEngine engine(sink, 8, 100);

    std::string a = "#a", b = "#b";
    while (engine.shard_index(a) == engine.shard_index(b)) b += "x";
    engine.create_room(a);
    engine.create_room(b);
    std::cout << "shard(" << a << ")=" << engine.shard_index(a)
              << "  shard(" << b << ")=" << engine.shard_index(b) << "\n";

    std::promise<void> t1_has_a, t2_has_b;
    auto f1 = t1_has_a.get_future();
    auto f2 = t2_has_b.get_future();

    std::thread th1([&] {
        auto la = engine.lock_room_shard(a);   
        t1_has_a.set_value();
        f2.wait();                            
        std::cout << "T1: держу A, беру B...\n";
        auto lb = engine.lock_room_shard(b);   
        std::cout << "T1: взял B (не должно напечататься)\n";
    });
    std::thread th2([&] {
        auto lb = engine.lock_room_shard(b);   
        t2_has_b.set_value();
        f1.wait();
        std::cout << "T2: держу B, беру A...\n";
        auto la = engine.lock_room_shard(a);   
        std::cout << "T2: взял A (не должно напечататься)\n";
    });

    th1.join();
    th2.join();
    std::cout << "Завершилось (при дедлоке этой строки не будет)\n";
}