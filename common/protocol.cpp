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
        putU32(b, u);
    }

    struct Reader {
        const uint8_t* d = nullptr;
        std::size_t n = 0, p = 0;
        bool ok = true;
        
        uint8_t u8() {
            if (p + 1 > n) { ok = false; return 0;}
            return d[p++];
        }
        uint16_t u16() {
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
            if (ok) std::memcpy(&v, &u, 4);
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
    

std::vector<uint8_t> frame(uint8_t type, const std::vector<uint8_t>& payload) {
    std::vector<uint8_t> out;
    out.reserve(TCP_HEADER_SIZE + payload.size());
    out.push_back(type);
    putU16(out, uint16_t(payload.size()));
    out.insert(out.end(), payload.begin(), payload.end());
    return out;
}

std::vector<uint8_t> make_join(const std::string& name) {
    std::string n = name.substr(0, MAX_NAME_LEN);
    std::vector<uint8_t> p;
    putU16(p, uint16_t(n.size()));
    p.insert(p.end(), n.begin(), n.end());
    return frame(MSG_JOIN, p);
}

std::vector<uint8_t> make_input(float x, float y) {
    std::vector<uint8_t> p;
    putF32(p, x);
    putF32(p, y);
    return frame(MSG_INPUT, p);
}

std::vector<uint8_t> make_leave() {
    return frame(MSG_LEAVE, {});
}
std::vector<uint8_t> make_split() {
    return frame(MSG_SPLIT, {});
}


std::vector<uint8_t> make_welcome(uint32_t id) {
    std::vector<uint8_t> p;
    putU32(p, id);
    return frame(MSG_WELCOME, p);
}

std::vector<uint8_t> make_died(uint32_t id) {
    std::vector<uint8_t> p;
    putU32(p, id);
    return frame(MSG_DIED, p);
}

std::vector<uint8_t> make_state(const std::vector<PlayerState>& ps, const std::vector<FoodState>& fs) {
    std::vector<uint8_t> p;
    putU16(p, uint16_t(ps.size()));
    for(const auto& pl : ps) {
        putU32(p, pl.id);
        putF32(p, pl.x);
        putF32(p, pl.y);
        putF32(p, pl.radius);
        putU32(p, pl.score);
        p.push_back(uint8_t(pl.name.size()));
        p.insert(p.end(), pl.name.begin(), pl.name.end());
    }
    putU16(p, uint16_t(fs.size()));
    for(const auto& f : fs) {
        putU32(p, f.id);
        putF32(p, f.x);
        putF32(p, f.y);
    }
    return frame(MSG_STATE, p);
}

bool parse_join(const std::vector<uint8_t>& p, JoinMsg& out) {
    if (p.size() < JOIN_SIZE) return false;
    Reader r{p.data(), p.size()};
    uint16_t len = r.u16();
    out.name = r.str(len);
    return r.ok;
}

bool parse_input(const std::vector<uint8_t>& p, InputMsg& out) {
    if (p.size() != INPUT_SIZE) return false;
    Reader r{p.data(), p.size()};
    out.x = r.f32();
    out.y = r.f32();
    return r.ok;
}

bool parse_welcome(const std::vector<uint8_t>& p, WelcomeMsg& out) {
    if (p.size() < 4) return false;
    Reader r{p.data(), p.size()};
    out.id = r.u32();
    return r.ok;
}

bool parse_died(const std::vector<uint8_t>& p, DiedMsg& out) {
    if (p.size() < 4) return false;
    Reader r{p.data(), p.size()};
    out.id = r.u32();
    return r.ok;
}

bool parse_state(const std::vector<uint8_t>& p, StateMsg& out) {
    Reader r{p.data(), p.size()};
    uint16_t np = r.u16();
    if(!r.ok) return false;
    out.players.reserve(np);
    for (uint16_t i = 0; i < np; ++i) {
        PlayerState pl;
        pl.id = r.u32();
        pl.x = r.f32();
        pl.y = r.f32();
        pl.radius = r.f32();
        pl.score = r.u32();
        uint8_t len = r.u8();
        pl.name = r.str(len);
        if (!r.ok) return false;
        out.players.push_back(std::move(pl));
    }

    uint16_t nf = r.u16();
    if (!r.ok) return false;
    out.food.reserve(nf);
    for (uint16_t i = 0; i < nf; ++i) {
        FoodState f;
        f.id = r.u32();
        f.x = r.f32();
        f.y = r.f32();
        if (!r.ok) return false;
        out.food.push_back(f);
    }
    return true;
  }

    bool extractFrame(std::string& buffer, uint8_t& type, std::vector<uint8_t>& payload) {
        if (buffer.size() < TCP_HEADER_SIZE) return false;
        const auto* d = reinterpret_cast<const uint8_t*>(buffer.data());
        uint16_t len = uint16_t(d[1] | (d[2]<<8));
        if (buffer.size() < TCP_HEADER_SIZE + len) return false;

        type = d[0];
        payload.assign(d + TCP_HEADER_SIZE, d + TCP_HEADER_SIZE + len);
        buffer.erase(0, TCP_HEADER_SIZE + len);
        return true;
    }
}
