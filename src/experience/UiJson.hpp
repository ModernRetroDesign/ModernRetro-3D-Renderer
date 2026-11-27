// SPDX-License-Identifier: MIT
#pragma once
#include <nlohmann/json.hpp>
#include <set>
#include <stdexcept>
#include <string>
#include <string_view>
#include <vector>
namespace mrr::ui::detail {
inline void need(bool condition,std::string_view why) {
    if(!condition)throw std::runtime_error("Application settings: "+std::string(why));
}
inline nlohmann::json parse(std::string_view bytes,std::size_t maximum) {
    need(bytes.size()<=maximum,"document size limit exceeded");
    std::vector<std::set<std::string>> keys;
    unsigned nodes=0;
    return nlohmann::json::parse(bytes,[&](int depth,nlohmann::json::parse_event_t event,nlohmann::json& value) {
        need(depth<=16 && ++nodes<=8192,"document structure limit exceeded");
        using Event=nlohmann::json::parse_event_t;
        if(event==Event::object_start)keys.emplace_back();
        if(event==Event::key)need(!keys.empty()&&keys.back().insert(value.get<std::string>()).second,"duplicate JSON key");
        if(event==Event::object_end)keys.pop_back();
        return true;
    });
}
inline bool key(std::string_view s) {
    if(s.empty()||s.size()>96||s.front()<'a'||s.front()>'z')return false;
    for(const unsigned char c:s)if(!((c>='a'&&c<='z')||(c>='0'&&c<='9')||c=='.'||c=='_'||c=='-'))return false;
    return true;
}
}
