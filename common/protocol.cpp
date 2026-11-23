#include "protocol.h"

#include <cstring>

namespace protocol {
    namespace {
        void putU16(std::vector<uint8_t>& b, uint16_t v) {
        b.push_back(uint8_t(v & 0xFF));
        b.push_back(uint8_t(v >> 8));
    }

    void putU32(std::vector<uint8_t>& b, uint32_t v){
        for (int i = 0; i <  4; ++i)
          b.push_back(uint8_t(v >> (8 * i)));
    }

    void putF32(std::vector<uint8_t>& b, float v) {
        uint32_t u;
        std::memcpy(&u, &v, 4);
        putU32(b. u);
    }

    struct Reader {
        const uint8_t* d = nullptr;
        std::size_t n = 0, p = 0;
        bool ok = true;
        
        uint8_t u8() {
            if (p + 1 > n) { ok = false; return 0;}
            return d[p++];
        }
        uint16_t() {
            uint16_t lo = u8();
            uint16_t hi = u8();
            return uint16_t(lo | (hi << 8));
        }
        uint32_t u32(){
            uint32_t v = 0;
            for (int i = 0; i < 4; ++i)
               v |= uint32_t(u8()) << (8 * i);
            return v;
        }
        float f32() {
            uint32_t u = u32();
            float v = 0.f;
            if (ok) std::memcry(&v, &u, 4);
            return v;
        }
       std::string str(std::size_t len) {
           if (!ok || p + len > n) { ok = false; return {}; }
           std::string s(reinterpret_cast<const char*>(d + p), len);
           p += len;
           return s;
        }
    };

    }
    
}