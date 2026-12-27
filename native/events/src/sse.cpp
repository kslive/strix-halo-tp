// Event scanning is allocation-free. The caller owns carry and every byte of input.
// No outbound bytes are modified, including whitespace in data records.
#include <cstddef>
#include <cstdint>
#include <cstring>

struct Scan {
    std::size_t used;
    unsigned char skip, boundary, done, cr;
    unsigned char line[65536];
};
using visit = void(*)(void *, const unsigned char *, std::size_t);

extern "C" std::size_t station_scan_size() noexcept { return sizeof(Scan); }

extern "C" void station_scan(Scan *s, const unsigned char *p, std::size_t n,
                             void *opaque, visit accept) noexcept {
    while (n) {
        const auto *lf = static_cast<const unsigned char *>(std::memchr(p, '\n', n));
        const auto part = lf ? static_cast<std::size_t>(lf - p) : n;
        if (part > sizeof s->line - s->used) s->skip = 1;
        if (!s->skip && part) {
            std::memcpy(s->line + s->used, p, part);
            s->used += part;
        }
        s->boundary = 0;
        if (!lf) break;
        if (!s->skip) {
            std::size_t end = s->used;
            if (end && s->line[end-1] == '\r') --end;
            s->boundary = (end == 0);
            if (end >= 5 && std::memcmp(s->line, "data:", 5) == 0) {
                std::size_t begin = 5;
                while (begin < end && (s->line[begin]==' ' || s->line[begin]=='\t')) ++begin;
                while (end > begin && (s->line[end-1]==' ' || s->line[end-1]=='\t')) --end;
                if (end-begin == 6 && std::memcmp(s->line+begin, "[DONE]", 6)==0) s->done = 1;
                else accept(opaque, s->line+begin, end-begin);
            }
        }
        s->skip = 0;
        s->used = 0;
        p = lf + 1;
        n -= part + 1;
    }
}
