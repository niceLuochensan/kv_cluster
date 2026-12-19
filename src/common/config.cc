#include "config.hpp"
#include "hash_ring.hpp"
#include "parse.hpp"

#include <fstream>
#include <sstream>
#include <unordered_map>

namespace {
    //Only apply in this cpp file
    bool fail(std::string* err, std::string_view msg) {
        if(err) *err = msg;
        return false;
    }

    std::string where(const std::string& path, std::size_t lineno) {
        return path + (lineno ? ":" + std::to_string(lineno) + ":" : ":");
    }

    bool valid_addr(std::string_view addr) {
        const auto pos = addr.rfind(':');
        if(pos == std::string_view::npos || pos == 0 || pos + 1 == addr.size())
            return false;
        std::uint32_t port{};
        if(!parse::parse_u32(addr.substr(pos + 1), port))
            return false;
        return port >= 1 && port <= 65535;
    }

    void normalize(std::string& s) {
        const auto h = s.find_first_of('#');
        if(h != std::string::npos) s.erase(h);

        constexpr std::string_view kWs = " \t\r\n";
        const auto b = s.find_first_not_of(kWs);
        if(b == std::string::npos) {
            s.clear();
            return;
        }
        const auto e = s.find_last_not_of(kWs);
        s.erase(e + 1);
        s.erase(0, b);
    }
}

bool kv::cluster_config::load_config(const std::string& path, std::string* err) {    
    std::string msg{};
    std::ifstream f(path);
    if(!f) {
        msg = where(path, 0) + " cannot open file";
        return fail(err, msg);
    }

    std::vector<node_config> temp_cluster;
    std::unordered_map<std::string, std::string> ids;
    std::unordered_map<std::string, std::string> addrs; 
    uint32_t temp_default = default_vnodes_;

    size_t lineno{};
//  If the config not change any status, it means that the status is not
//  vnodes or nodes, should return error
    int status = 0;
    auto test_status = [&status](std::string_view s) -> void {
        if(s == "[vnodes]")     status = 1;
        else if(s == "[nodes]") status = 2;
        else if(s.starts_with("[")) status = 3;
        else    return;
    };

    std::string line{};
    while(std::getline(f, line)) {
        lineno++;
        normalize(line);
        if(line.empty())    continue;
        if(line == "[nodes]" && status == 0) {
            msg = where(path, lineno) + " not declare vnodes before nodes";
            return fail(err, msg);
        }
        test_status(line);
        if(line == "[vnodes]" || line == "[nodes]")   continue;
        if(status == 0) {
            msg = where(path, lineno) + " data before any section header";
            return fail(err, msg);
        }else if(status == 3) {
            msg = where(path, lineno) + " unknown section header (want [vnodes] or [nodes])";
            return fail(err, msg);
        }else if(status == 2) {
            node_config nc;
            std::string server_name{}, addr{}, str_count{}, extra{};
            uint32_t count{};
            std::istringstream ls(line);
            if(ls >> server_name >> addr) {
                nc.server_name_ = server_name;
                nc.addr_ = addr;
                if(!valid_addr(addr)) {
                    msg = where(path, lineno) + " invalid address '" + addr + "'";
                    return fail(err, msg);
                }
            }else {
                msg = where(path, lineno) + " expected '<id> <addr> [vnodes]'";
                return fail(err, msg);
            }

            if(!(ls >> str_count)) {
                count = temp_default;
            }else {
                if(!parse::parse_u32(str_count, count)) {
                    msg = where(path, lineno) + " invalid vnodes '" + str_count + "'";
                    return fail(err, msg);
                }
                if(count < 1 || count > consistent_hash::MaxVNodes) {
                    msg = where(path, lineno) + " vnodes out of range [1, " + std::to_string(consistent_hash::MaxVNodes) + "]";
                    return fail(err, msg);
                }
            }
            if(ls >> extra) {
                msg = where(path, lineno) + " extra value there";
                return fail(err, msg);
            }
            nc.v_nodes_ = count;
            if(auto [it, ok] = ids.emplace(nc.server_name_, nc.addr_); !ok) {
                msg = where(path, lineno) + " duplicate server_name '" + nc.server_name_ + "' (already at " + it->second + ")";
                return fail(err, msg);
            }
            if(auto [it, ok] = addrs.emplace(nc.addr_, nc.server_name_); !ok) {
                msg = where(path, lineno) + " addr '" + nc.addr_ + "' already used by '" + it->second + "'";
                return fail(err, msg);
            }
            temp_cluster.emplace_back(nc);
        }else {
            std::istringstream ls(line);
            std::string str_default{}, str_equal{}, str_count{}, extra{};
            uint32_t count{};
            if(!(ls >> str_default >> str_equal) || (str_default != "default" || str_equal != "=")) {
                msg = where(path, lineno) + " expected 'default = <n>'";
                return fail(err, msg);
            }
            if(ls >> str_count) {
                if(!parse::parse_u32(str_count, count)) {
                    msg = where(path, lineno) + " invalid number '" + str_count + "'";
                    return fail(err, msg);
                }
                if(count < 1 || count > consistent_hash::MaxVNodes) {
                    msg = where(path, lineno) + " default out of range [1, " + std::to_string(consistent_hash::MaxVNodes) + "]";
                    return fail(err, msg);
                }
                temp_default = count;
            } else {
                msg = where(path, lineno) + " expected a number after '='";
                return fail(err, msg);
            }
            if(ls >> extra) {
                msg = where(path, lineno) + " extra value there";
                return fail(err, msg);
            }
        }
    }

    if(temp_cluster.empty()) {
        msg = where(path, 0) + " no [nodes] entries";
        return fail(err, msg);
    }

    nodes_ = std::move(temp_cluster);
    default_vnodes_ = temp_default;

    return true;
}

void kv::cluster_config::build_ring(kv::consistent_hash& ch) const {
    ch.clear();
    for(const auto& node : nodes_) {
        ch.add_node(node.server_name_, node.v_nodes_);
    }
}

const kv::node_config* kv::cluster_config::find_node(std::string_view server_name) const {
    for(const auto& node : nodes_) {
        if(node.server_name_ == server_name) return &node;
    }

    return nullptr;
}

bool kv::cluster_config::empty() const {
    return nodes_.empty();
}

std::size_t kv::cluster_config::count() const noexcept{
    return nodes_.size();
}
