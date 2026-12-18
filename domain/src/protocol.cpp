#include "protocol.hpp"
#include <algorithm>
#include <cctype>
#include <cstdio>
#include <stdexcept>

namespace proto {

bool Message::is_numeric() const {
    return verb.size() == 3 &&
           std::all_of(verb.begin(), verb.end(),
                       [](unsigned char c) { return std::isdigit(c) != 0; });
}

std::uint16_t Message::numeric() const {
    if (!is_numeric()) return 0;
    return static_cast<std::uint16_t>(std::stoi(verb));
}

static bool has_crlf(std::string_view s) {
    return s.find_first_of("\r\n") != std::string_view::npos;
}

std::string encode(const Message& m) {
    if (m.verb.empty() || m.verb.find(' ') != std::string::npos || has_crlf(m.verb))
        throw std::invalid_argument("encode: некорректная команда");
    if (has_crlf(m.prefix) || m.prefix.find(' ') != std::string::npos)
        throw std::invalid_argument("encode: некорректный префикс");

    std::string out;
    if (!m.prefix.empty()) { out += ':'; out += m.prefix; out += ' '; }
    out += m.verb;

    for (std::size_t i = 0; i < m.params.size(); ++i) {
        const auto& p = m.params[i];
        if (has_crlf(p)) throw std::invalid_argument("encode: CR/LF в параметре");
        const bool last = (i + 1 == m.params.size());
        out += ' ';
        // Последний параметр с пробелами / пустой / начинающийся с ':' — trailing.
        if (last && (p.empty() || p.find(' ') != std::string::npos || p.front() == ':')) {
            out += ':';
            out += p;
        } else {
            if (p.empty() || p.front() == ':' || p.find(' ') != std::string::npos)
                throw std::invalid_argument("encode: некорректный средний параметр");
            out += p;
        }
    }
    out += "\r\n";
    if (out.size() > MAX_LINE) throw std::invalid_argument("encode: строка длиннее MAX_LINE");
    return out;
}

static bool parse_line(std::string_view line, Message& out, std::string& err) {
    std::size_t i = 0;
    auto skip_spaces = [&] { while (i < line.size() && line[i] == ' ') ++i; };

    skip_spaces();
    if (i >= line.size()) { err = "пустая строка"; return false; }

    if (line[i] == ':') {
        const std::size_t start = ++i;
        while (i < line.size() && line[i] != ' ') ++i;
        out.prefix = std::string(line.substr(start, i - start));
        if (out.prefix.empty()) { err = "пустой префикс"; return false; }
        skip_spaces();
    }

    {
        const std::size_t start = i;
        while (i < line.size() && line[i] != ' ') ++i;
        out.verb = std::string(line.substr(start, i - start));
        if (out.verb.empty()) { err = "нет команды"; return false; }

        const bool digits = out.verb.size() == 3 &&
            std::all_of(out.verb.begin(), out.verb.end(),
                        [](unsigned char c) { return std::isdigit(c) != 0; });
        const bool alpha = std::all_of(out.verb.begin(), out.verb.end(),
                        [](unsigned char c) { return std::isalpha(c) != 0; });
        if (!digits && !alpha) { err = "некорректная команда: " + out.verb; return false; }
        if (alpha)
            for (auto& c : out.verb) c = static_cast<char>(std::toupper(static_cast<unsigned char>(c)));
    }

    for (;;) {
        skip_spaces();
        if (i >= line.size()) break;
        if (line[i] == ':') {
            ++i;
            out.params.push_back(std::string(line.substr(i)));   
            break;
        }
        const std::size_t start = i;
        while (i < line.size() && line[i] != ' ') ++i;
        out.params.push_back(std::string(line.substr(start, i - start)));
        if (out.params.size() > MAX_PARAMS) { err = "слишком много параметров"; return false; }
    }
    return true;
}

DecodeResult decode(std::string_view buffer) {
    DecodeResult r;
    const auto nl = buffer.find('\n');

    if (nl == std::string_view::npos) {
      
        if (buffer.size() > MAX_LINE) {
            r.status = Status::Error;
            r.error_code = 512;
            r.error = "строка длиннее допустимого предела";
            r.consumed = buffer.size();
        } else {
            r.status = Status::NeedMore;
        }
        return r;
    }

    if (nl == 0 || buffer[nl - 1] != '\r') {
        r.status = Status::Error;
        r.error_code = 461;
        r.error = "ожидается CRLF, получен одиночный LF";
        r.consumed = nl + 1;
        return r;
    }

    if (nl + 1 > MAX_LINE) {
        r.status = Status::Error;
        r.error_code = 512;
        r.error = "строка длиннее допустимого предела";
        r.consumed = nl + 1;
        return r;
    }

    Message m;
    std::string err;
    if (!parse_line(buffer.substr(0, nl - 1), m, err)) {
        r.status = Status::Error;
        r.error_code = 421;
        r.error = err;
        r.consumed = nl + 1;
        return r;
    }

    r.status = Status::Ok;
    r.message = std::move(m);
    r.consumed = nl + 1;
    return r;
}

Message numeric_reply(std::uint16_t code, std::vector<std::string> params, std::string prefix) {
    Message m;
    m.prefix = std::move(prefix);
    char buf[8];
    std::snprintf(buf, sizeof buf, "%03u", static_cast<unsigned>(code));
    m.verb = buf;
    m.params = std::move(params);
    return m;
}

// Сетевой порядок байт: старший байт первым.
std::string be16(std::uint16_t v) {
    std::string s(2, '\0');
    s[0] = static_cast<char>((v >> 8) & 0xFF);
    s[1] = static_cast<char>(v & 0xFF);
    return s;
}

std::uint16_t read_be16(std::string_view b) {
    return static_cast<std::uint16_t>(
        (static_cast<unsigned char>(b[0]) << 8) | static_cast<unsigned char>(b[1]));
}

std::string encode_binary(std::string_view payload) {
    if (payload.size() > 0xFFFF) throw std::invalid_argument("payload слишком велик");
    return be16(static_cast<std::uint16_t>(payload.size())) + std::string(payload);
}

} 