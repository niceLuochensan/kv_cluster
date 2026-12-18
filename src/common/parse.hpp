#ifndef PARSE_HPP
#define PARSE_HPP

#include <string_view>
#include <cstdint>
#include <charconv>

namespace parse {
    
    bool parse_u32(std::string_view s, std::uint32_t& out);

}

#endif //PARSE_HPP