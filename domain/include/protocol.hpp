#pragma once
#include <cstddef>
#include <cstdint>
#include <string>
#include <string_view>
#include <vector>

namespace proto {

inline constexpr std::size_t MAX_LINE   = 4096;  
inline constexpr std::size_t IRC_LIMIT  = 512;   
inline constexpr std::size_t MAX_PARAMS = 15;

struct Message {
    std::string prefix;                
    std::string verb;                 
    std::vector<std::string> params;   

    bool is_numeric() const;
    std::uint16_t numeric() const;     

    friend bool operator==(const Message&, const Message&) = default;
};

enum class Status { Ok, NeedMore, Error };

struct DecodeResult {
    Status status = Status::NeedMore;
    Message message;                   
    std::size_t consumed = 0;          
    std::uint16_t error_code = 0;      
    std::string error;                 
};

std::string encode(const Message& m);

DecodeResult decode(std::string_view buffer);

Message numeric_reply(std::uint16_t code, std::vector<std::string> params,
                      std::string prefix = "chat.server");


std::string be16(std::uint16_t v);
std::uint16_t read_be16(std::string_view b);
std::string encode_binary(std::string_view payload);   

} 