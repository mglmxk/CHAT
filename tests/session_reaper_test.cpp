#include "session_reaper.hpp"
#include "std_engine.hpp"
#include "adapters/fake_clock.hpp"
#include "adapters/memory_log_sink.hpp"
#include "adapters/vector_event_publisher.hpp"
#include <iostream>

static int failures = 0;
#define CHECK(c) do { if(!(c)) { std::cout << "  FAIL " << __LINE__ << ": " #c "\n"; ++failures; } } while(0)

int main() {
    FakeClock clock;
    MemoryLogSink sink;
    VectorEventPublisher pub;
    StdEngine store(sink);
    store.create_room("#a");

    SessionReaper reaper(store, clock, pub,
                         std::chrono::milliseconds(3600000),
                         std::chrono::milliseconds(10000));

    {   
        auto user = std::make_shared<User>("Никита");
        store.add_participant("#a", user);
        reaper.join("Никита", "#a", user);
    }

    CHECK(reaper.active_sessions() == 1);
    CHECK(reaper.has_session("Никита"));
    CHECK(store.active_participants("#a") == 1);


    clock.advance(std::chrono::seconds(5));
    reaper.touch("Никита");
    clock.advance(std::chrono::seconds(7));  
    reaper.sweep();
    CHECK(reaper.has_session("Никита"));
    CHECK(reaper.reaped_total() == 0);

    clock.advance(std::chrono::seconds(11));
    reaper.sweep();
    CHECK(!reaper.has_session("Никита"));
    CHECK(reaper.reaped_total() == 1);
    CHECK(store.active_participants("#a") == 0);   

    bool saw_left = false;
    for (auto& e : pub.events()) if (e.type == "UserLeft") saw_left = true;
    CHECK(saw_left);


    reaper.sweep();
    reaper.sweep();
    CHECK(reaper.reaped_total() == 1);

    reaper.stop();   
    std::cout << (failures ? "ЕСТЬ ПАДЕНИЯ\n" : "ВСЕ ТЕСТЫ СБОРЩИКА ПРОШЛИ\n");
    return failures ? 1 : 0;
}