#include "parse.hpp"

//parse函数，导入string_view，导入需要装进去的容器out
//string_view的作用是，0开销直线访问拿到的argv包
bool parse::parse_u32(std::string_view s, std::uint32_t& out) {
    //如果s为空，直接返回解析失败
    if(s.empty())   return false;
    //拿到头指针和尾指针，交给from_chars去处理
    const char* start = s.data();
    const char* end = s.data() + s.size();

    //from_chars转换为uint32，返回一个指针ptr和ec。
    //其中，ptr是指向最后通过的时候的指针，ec是from_char返回的“错误码”
    auto [ptr, ec] = std::from_chars(start, end, out);

    //如果ptr指的不是末尾，这说明此时ptr指的可能是字符等东西。
    //如果ec不是std::errc{}，说明出现了一些问题，比如数据溢出
    return ec == std::errc{} && ptr == end;
}
