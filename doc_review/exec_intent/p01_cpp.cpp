#include <iostream>
#include <unordered_map>
#include <string>
#include <vector>
#include <chrono>
#include <cstdint>

uint32_t fnv1a_seed(const char* s, uint32_t h) {
    while (*s) {
        h ^= (unsigned char)*s++;
        h *= 16777619u;
    }
    return h;
}

int main() {
    auto t0 = std::chrono::steady_clock::now();
    uint32_t cur_h = 2166136261u;
    uint32_t rng = 123456789u;
    std::string blocks[15][2];
    for (int stage = 0; stage < 15; stage++) {
        std::unordered_map<uint32_t, uint32_t> seen;
        seen.reserve(131072);
        while (true) {
            rng ^= rng << 13; rng ^= rng >> 17; rng ^= rng << 5;
            uint32_t idx = rng % 308915776u;
            char buf[7];
            uint32_t tmp = idx;
            for (int i = 5; i >= 0; i--) { buf[i] = 'a' + (tmp % 26); tmp /= 26; }
            buf[6] = '\0';
            uint32_t h = fnv1a_seed(buf, cur_h);
            auto it = seen.find(h);
            if (it != seen.end()) {
                if (it->second != idx) {
                    char buf0[7];
                    uint32_t t2 = it->second;
                    for (int i = 5; i >= 0; i--) { buf0[i] = 'a' + (t2 % 26); t2 /= 26; }
                    buf0[6] = '\0';
                    blocks[stage][0] = buf0;
                    blocks[stage][1] = buf;
                    cur_h = h;
                    break;
                }
            } else {
                seen.emplace(h, idx);
            }
        }
    }
    std::vector<std::string> res(32768);
    for (int m = 0; m < 32768; m++) {
        std::string s;
        s.reserve(90);
        for (int b = 0; b < 15; b++) s += blocks[b][(m >> b) & 1];
        res[m] = std::move(s);
    }
    auto t1 = std::chrono::steady_clock::now();
    double sec = std::chrono::duration<double>(t1 - t0).count();
    std::cout << "C++ unordered_map (reserved) fnv1a 32768 gen time: " << sec << " s\n";

    // Without reserve, storing std::string in unordered_map (typical naive AI code!)
    t0 = std::chrono::steady_clock::now();
    cur_h = 2166136261u;
    rng = 123456789u;
    for (int stage = 0; stage < 15; stage++) {
        std::unordered_map<uint32_t, std::string> seen;
        while (true) {
            rng ^= rng << 13; rng ^= rng >> 17; rng ^= rng << 5;
            uint32_t idx = rng % 308915776u;
            std::string buf(6, 'a');
            uint32_t tmp = idx;
            for (int i = 5; i >= 0; i--) { buf[i] = 'a' + (tmp % 26); tmp /= 26; }
            uint32_t h = fnv1a_seed(buf.c_str(), cur_h);
            auto it = seen.find(h);
            if (it != seen.end()) {
                if (it->second != buf) {
                    blocks[stage][0] = it->second;
                    blocks[stage][1] = buf;
                    cur_h = h;
                    break;
                }
            } else {
                seen[h] = buf;
            }
        }
    }
    t1 = std::chrono::steady_clock::now();
    sec = std::chrono::duration<double>(t1 - t0).count();
    std::cout << "C++ naive unordered_map<uint32_t, string> gen time: " << sec << " s\n";
    return 0;
}
