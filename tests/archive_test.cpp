#include "archiver.hpp"
#include "std_engine.hpp"
#include "thread_pool.hpp"
#include "message_factory.hpp"
#include "adapters/fake_clock.hpp"
#include "adapters/memory_log_sink.hpp"
#include <fstream>
#include <sstream>
#include <iostream>
#include <cstdio>

int main() {
    FakeClock clock;
    MemoryLogSink sink;
    StdEngine store(sink);
    MessageFactory factory(clock);
    store.create_room("#a");
    store.post("#a", factory.text("Никита", "раз"));
    store.post("#a", factory.text("Сема", "два"));
    store.post("#a", factory.text("Никита", "три"));

    ThreadPool pool(2);
    Archiver archiver(store, pool);

    const std::string path = "/tmp/chat_archive_test.txt";
    std::remove(path.c_str());

    auto fut = archiver.archive("#a", path);   
    size_t n = fut.get();                      
    if (n != 3) { std::cout << "FAIL: ожидалось 3, получили " << n << "\n"; return 1; }

    std::ifstream in(path);
    std::stringstream ss; ss << in.rdbuf();
    std::string content = ss.str();
    if (content.find("Никита: раз") == std::string::npos ||
        content.find("Сема: два") == std::string::npos) {
        std::cout << "FAIL: содержимое неверно:\n" << content << "\n"; return 1;
    }
    std::remove(path.c_str());
    std::cout << "OK: архив создан, future вернул " << n << ", содержимое корректно\n";
    return 0;
}