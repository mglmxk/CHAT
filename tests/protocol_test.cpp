#include "protocol.hpp"
#include <algorithm>
#include <iostream>
#include <string>
#include <vector>

static int failures = 0;
#define CHECK(c) do { if(!(c)) { std::cout << "  FAIL " << __LINE__ << ": " #c "\n"; ++failures; } } while(0)

using proto::Message;
using proto::Status;

static std::vector<Message> feed(std::string_view wire, const std::vector<std::size_t>& chunks) {
    std::string buf;
    std::vector<Message> out;
    std::size_t pos = 0, ci = 0;

    auto drain = [&] {
        for (;;) {
            auto r = proto::decode(buf);
            if (r.status != Status::Ok) break;
            out.push_back(r.message);
            buf.erase(0, r.consumed);
        }
    };

    while (pos < wire.size()) {
        std::size_t n = std::min(chunks[ci % chunks.size()], wire.size() - pos);
        ++ci;
        buf.append(wire.substr(pos, n));
        pos += n;
        drain();
    }
    drain();
    return out;
}

static void roundtrip(const char* label, const Message& m) {
    const std::string wire = proto::encode(m);

    auto r = proto::decode(wire);
    CHECK(r.status == Status::Ok);
    CHECK(r.consumed == wire.size());
    CHECK(r.message == m);

    for (const auto& chunks : std::vector<std::vector<std::size_t>>{{1}, {2}, {1,3,2,7,4}}) {
        auto got = feed(wire, chunks);
        CHECK(got.size() == 1);
        if (got.size() == 1) CHECK(got[0] == m);
    }

    for (std::size_t cut = 0; cut < wire.size(); ++cut) {
        auto p = proto::decode(wire.substr(0, cut));
        CHECK(p.status == Status::NeedMore);
    }
    std::cout << "  roundtrip OK: " << label << " (" << wire.size() << " байт)\n";
}

int main() {
    std::cout << "=== roundtrip: команды ===\n";
    roundtrip("NICK",    Message{"", "NICK",    {"Никита"}});
    roundtrip("USER",    Message{"", "USER",    {"nikita", "0", "*", "Nikita Real"}});
    roundtrip("JOIN",    Message{"", "JOIN",    {"#demo"}});
    roundtrip("PART",    Message{"", "PART",    {"#demo", "пока всем"}});
    roundtrip("QUIT",    Message{"", "QUIT",    {"ушёл"}});
    roundtrip("PING",    Message{"", "PING",    {"chat.server"}});
    roundtrip("PRIVMSG", Message{"", "PRIVMSG", {"#demo", "привет мир"}});
    roundtrip("пустой trailing", Message{"", "PRIVMSG", {"#demo", ""}});
    roundtrip("trailing с ':'",  Message{"", "PRIVMSG", {"#demo", ":не двоеточие"}});

    std::cout << "=== roundtrip: типы содержимого ===\n";
    roundtrip("текст",    Message{"", "PRIVMSG", {"#demo", "обычный текст"}});
    roundtrip("системное",Message{"", "NOTICE",  {"#demo", "Тема: обсуждение"}});
    roundtrip("реакция",  Message{"", "PRIVMSG", {"#demo", "\x01REACT 3 👍\x01"}});
    roundtrip("файл",     Message{"", "PRIVMSG", {"#demo", "\x01FILE cat.png 1024 http://x/cat.png\x01"}});

    std::cout << "=== roundtrip: ответы сервера ===\n";
    roundtrip("001", proto::numeric_reply(1,   {"Никита", "Добро пожаловать в чат"}));
    roundtrip("002", proto::numeric_reply(2,   {"Никита", "Ваш хост chat.server"}));
    roundtrip("004", proto::numeric_reply(4,   {"Никита", "chat.server", "1.0", "io", "nt"}));
    roundtrip("332", proto::numeric_reply(332, {"Никита", "#demo", "Тема комнаты"}));
    roundtrip("353", proto::numeric_reply(353, {"Никита", "=", "#demo", "Никита Сема"}));
    roundtrip("366", proto::numeric_reply(366, {"Никита", "#demo", "Конец списка"}));
    roundtrip("PONG", Message{"chat.server", "PONG", {"chat.server"}});

    std::cout << "=== roundtrip: ошибки ===\n";
    roundtrip("401", proto::numeric_reply(401, {"Никита", "#nope", "Нет такой комнаты"}));
    roundtrip("421", proto::numeric_reply(421, {"Никита", "BLAH", "Неизвестная команда"}));
    roundtrip("431", proto::numeric_reply(431, {"Никита", "Не задан ник"}));
    roundtrip("433", proto::numeric_reply(433, {"Никита", "Никита", "Ник уже занят"}));
    roundtrip("461", proto::numeric_reply(461, {"Никита", "JOIN", "Недостаточно параметров"}));
    roundtrip("512", proto::numeric_reply(512, {"Никита", "Строка слишком длинная"}));

    std::cout << "=== склейка: несколько сообщений в одном буфере ===\n";
    {
        Message a{"", "NICK", {"Никита"}};
        Message b{"", "JOIN", {"#demo"}};
        Message c{"", "PRIVMSG", {"#demo", "привет"}};
        const std::string wire = proto::encode(a) + proto::encode(b) + proto::encode(c);

        for (const auto& chunks : std::vector<std::vector<std::size_t>>{
                 {wire.size()}, {1}, {2}, {5,1,9,2}}) {
            auto got = feed(wire, chunks);
            CHECK(got.size() == 3);
            if (got.size() == 3) {
                CHECK(got[0] == a);
                CHECK(got[1] == b);
                CHECK(got[2] == c);
            }
        }
        std::cout << "  склейка OK при любой нарезке\n";
    }

    std::cout << "=== ошибки формата ===\n";
    {
        auto r = proto::decode("\r\n");
        CHECK(r.status == Status::Error);
        CHECK(r.consumed == 2);
    }
    {
        auto r = proto::decode("NICK x\n");          
        CHECK(r.status == Status::Error);
        CHECK(r.error_code == 461);
    }
    {
        auto r = proto::decode("12 x\r\n");            
        CHECK(r.status == Status::Error);
        CHECK(r.error_code == 421);
    }
    {
        std::string many = "PRIVMSG";
        for (int i = 0; i < 20; ++i) many += " p" + std::to_string(i);
        many += "\r\n";
        auto r = proto::decode(many);
        CHECK(r.status == Status::Error);
    }
    {
        std::string huge(proto::MAX_LINE + 10, 'x');
        auto r = proto::decode(huge);
        CHECK(r.status == Status::Error);
        CHECK(r.error_code == 512);
    }
    {
        std::string huge = "PRIVMSG #demo :" + std::string(proto::MAX_LINE, 'x') + "\r\n";
        auto r = proto::decode(huge);
        CHECK(r.status == Status::Error);
        CHECK(r.error_code == 512);
    }
    std::cout << "  ошибки формата OK\n";

    std::cout << "=== сетевой порядок байт (бинарный вариант) ===\n";
    {
        auto b = proto::be16(0x1234);
        CHECK(static_cast<unsigned char>(b[0]) == 0x12);
        CHECK(static_cast<unsigned char>(b[1]) == 0x34);
        CHECK(proto::read_be16(b) == 0x1234);

        auto frame = proto::encode_binary("hello");
        CHECK(frame.size() == 7);
        CHECK(proto::read_be16(frame.substr(0, 2)) == 5);
        CHECK(frame.substr(2) == "hello");
    }
    std::cout << "  big-endian OK\n";

    std::cout << "=== реальный трафик ngIRCd 27 ===\n";
    {
        struct Case { const char* line; const char* prefix; const char* verb;
                      std::vector<std::string> params; };
        const std::vector<Case> cases = {
            {":irc.example.net 001 nikita :Welcome to the Internet Relay Network nikita!~nikita@172.17.0.1",
             "irc.example.net", "001",
             {"nikita", "Welcome to the Internet Relay Network nikita!~nikita@172.17.0.1"}},

            {":irc.example.net 005 nikita RFC2812 IRCD=ngIRCd CHARSET=UTF-8 CASEMAPPING=ascii "
             "PREFIX=(qaohv)~&@%+ CHANTYPES=#&+ CHANMODES=beI,k,l,imMnOPqQrRstvVz "
             "CHANLIMIT=#&+:50 :are supported on this server",
             "irc.example.net", "005",
             {"nikita", "RFC2812", "IRCD=ngIRCd", "CHARSET=UTF-8", "CASEMAPPING=ascii",
              "PREFIX=(qaohv)~&@%+", "CHANTYPES=#&+", "CHANMODES=beI,k,l,imMnOPqQrRstvVz",
              "CHANLIMIT=#&+:50", "are supported on this server"}},

            {":nikita!~nikita@172.17.0.1 JOIN :#demo",
             "nikita!~nikita@172.17.0.1", "JOIN", {"#demo"}},

            {":irc.example.net 353 nikita = #demo :@nikita",
             "irc.example.net", "353", {"nikita", "=", "#demo", "@nikita"}},

            {":irc.example.net 366 nikita #demo :End of NAMES list",
             "irc.example.net", "366", {"nikita", "#demo", "End of NAMES list"}},

            {"ERROR :Closing connection: nikita[~nikita@172.17.0.1] (\"bye\")",
             "", "ERROR", {"Closing connection: nikita[~nikita@172.17.0.1] (\"bye\")"}},
        };

        for (const auto& c : cases) {
            const std::string wire = std::string(c.line) + "\r\n";
            auto r = proto::decode(wire);
            CHECK(r.status == Status::Ok);
            CHECK(r.consumed == wire.size());
            CHECK(r.message.prefix == c.prefix);
            CHECK(r.message.verb == c.verb);
            CHECK(r.message.params == c.params);
        }

        std::string burst;
        for (const auto& c : cases) burst += std::string(c.line) + "\r\n";
        auto got = feed(burst, {1});
        CHECK(got.size() == cases.size());
        for (std::size_t i = 0; i < got.size() && i < cases.size(); ++i) {
            CHECK(got[i].verb == cases[i].verb);
            CHECK(got[i].params == cases[i].params);
        }
        std::cout << "  реальные кадры разобраны, склейка по 1 байту OK\n";
    }

    std::cout << (failures ? "\nЕСТЬ ПАДЕНИЯ\n" : "\nВСЕ ТЕСТЫ ПРОТОКОЛА ПРОШЛИ\n");
    return failures ? 1 : 0;
}