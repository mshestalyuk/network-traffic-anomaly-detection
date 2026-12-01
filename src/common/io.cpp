#include "tcd/io.hpp"

#include <cstdio>
#include <cstdlib>
#include <fstream>
#include <sstream>
#include <stdexcept>

namespace tcd {

Stream load_stream(const std::string& path) {
    std::ifstream f(path);
    if (!f)
        throw std::runtime_error("cannot open " + path);
    std::stringstream buf;
    buf << f.rdbuf();
    std::string data = buf.str();

    std::size_t nl = data.find('\n');
    std::string header = data.substr(0, nl);
    if (!header.empty() && header.back() == '\r')
        header.pop_back();
    if (nl == std::string::npos || header != "timestamp,length,iat")
        throw std::runtime_error(path + ": expected header timestamp,length,iat");

    Stream s;
    s.timestamp.reserve(data.size() / 24);
    s.length.reserve(data.size() / 24);
    s.iat.reserve(data.size() / 24);

    const char* p = data.c_str() + nl + 1;
    std::size_t line = 1;
    while (*p) {
        char* end;
        double ts = std::strtod(p, &end);
        if (end == p)
            break;
        line++;
        float len = 0, iat = 0;
        bool ok = *end == ',';
        if (ok) {
            p = end + 1;
            len = std::strtof(p, &end);
            ok = end != p && *end == ',';
        }
        if (ok) {
            p = end + 1;
            iat = std::strtof(p, &end);
            ok = end != p;
        }
        if (!ok)
            throw std::runtime_error(path + ": bad line " + std::to_string(line));

        s.timestamp.push_back(ts);
        s.length.push_back(len);
        s.iat.push_back(iat);

        p = end;
        while (*p && *p != '\n')
            p++;
        if (*p)
            p++;
    }
    return s;
}

void write_results(const std::string& path, const std::vector<WindowResult>& results) {
    FILE* f = std::fopen(path.c_str(), "w");
    if (!f)
        throw std::runtime_error("cannot write " + path);
    std::fprintf(f, "window,first_record,last_record,t_start,t_end,distance,alarm\n");
    for (const auto& r : results)
        std::fprintf(f, "%zu,%zu,%zu,%.6f,%.6f,%.12f,%d\n", r.index, r.first_record, r.last_record,
                     r.t_start, r.t_end, r.distance, r.alarm ? 1 : 0);
    std::fclose(f);
}

}
