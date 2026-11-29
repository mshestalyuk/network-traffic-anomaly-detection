#include "tcd/io.hpp"

#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <fstream>
#include <iterator>
#include <stdexcept>

namespace tcd {

Stream load_stream(const std::string& path) {
    std::ifstream f(path, std::ios::binary);
    if (!f) throw std::runtime_error("cannot open " + path);
    const std::string data((std::istreambuf_iterator<char>(f)), std::istreambuf_iterator<char>());

    const char* p   = data.c_str();
    const char* end = p + data.size();

    const char* nl = std::strchr(p, '\n');
    if (!nl) throw std::runtime_error(path + ": missing header");
    std::string header(p, nl);
    if (!header.empty() && header.back() == '\r') header.pop_back();
    if (header != "timestamp,length,iat")
        throw std::runtime_error(path + ": expected header 'timestamp,length,iat', got '" + header + "'");
    p = nl + 1;

    Stream s;
    s.timestamp.reserve(data.size() / 24);
    s.length.reserve(data.size() / 24);
    s.iat.reserve(data.size() / 24);

    std::size_t line = 1;
    while (p < end) {
        char* q = nullptr;
        const double ts = std::strtod(p, &q);
        if (q == p) break;                       // trailing whitespace / EOF
        ++line;
        if (*q != ',') throw std::runtime_error(path + ": bad line " + std::to_string(line));
        p = q + 1;
        const float len = std::strtof(p, &q);
        if (q == p || *q != ',') throw std::runtime_error(path + ": bad line " + std::to_string(line));
        p = q + 1;
        const float iat = std::strtof(p, &q);
        if (q == p) throw std::runtime_error(path + ": bad line " + std::to_string(line));
        p = q;
        while (p < end && *p != '\n') ++p;
        ++p;

        s.timestamp.push_back(ts);
        s.length.push_back(len);
        s.iat.push_back(iat);
    }
    return s;
}

void write_results(const std::string& path, const std::vector<WindowResult>& results) {
    std::FILE* f = std::fopen(path.c_str(), "w");
    if (!f) throw std::runtime_error("cannot write " + path);
    std::fprintf(f, "window,first_record,last_record,t_start,t_end,distance,alarm\n");
    for (const auto& r : results)
        std::fprintf(f, "%zu,%zu,%zu,%.6f,%.6f,%.12f,%d\n", r.index, r.first_record,
                     r.last_record, r.t_start, r.t_end, r.distance, r.alarm ? 1 : 0);
    std::fclose(f);
}

}  // namespace tcd
