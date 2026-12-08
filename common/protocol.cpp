#include "protocol.h"

#include <cstring>

namespace protocol {
namespace {

// Все целые числа кладутся младшим байтом вперёд.
// Число 0x00000102 (258) на проводе выглядит как байты 02 01 00 00, не 00 00 01 02.
//
// float нельзя переводить в текст и нельзя приводить к uint32 через static_cast:
// static_cast отбросил бы дробную часть. memcpy копирует те же 4 байта,
// которыми число лежит в памяти (битовый образ IEEE-754). На приёме те же
// 4 байта memcpy-ем обратно во float. static_assert рядом стережёт, что
// float на этой платформе именно 32-битный: иначе раскладка кадра разъедется.

void putU16(std::vector<uint8_t>& bytes, uint16_t value)
{
    bytes.push_back(static_cast<uint8_t>(value & 0xFF));
    bytes.push_back(static_cast<uint8_t>(value >> 8));
}

void putU32(std::vector<uint8_t>& bytes, uint32_t value)
{
    for (int shift = 0; shift < 32; shift += 8)
        bytes.push_back(static_cast<uint8_t>(value >> shift));
}

void putF32(std::vector<uint8_t>& bytes, float value)
{
    uint32_t raw = 0;
    static_assert(sizeof(float) == 4, "протокол ждёт 32-битный float");
    std::memcpy(&raw, &value, sizeof(raw));
    putU32(bytes, raw);
}

// Имя внутри STATE и RECORD_LIST: один байт длины и сами байты UTF-8.
// Байт длины не больше 255, а имя ещё и режется до MAX_NAME_LEN (32).
// JOIN устроен иначе: там длина — uint16, исторически отдельное поле.
// Ноль внутри имени допустим только как байт UTF-8, не как конец строки C:
// длина задана явно, strlen по кадру не вызывается.
void putName(std::vector<uint8_t>& bytes, const std::string& name)
{
    const std::string clipped = name.substr(0, MAX_NAME_LEN);
    bytes.push_back(static_cast<uint8_t>(clipped.size()));
    bytes.insert(bytes.end(), clipped.begin(), clipped.end());
}

// Курсор по уже принятому пакету.
// data/size — вся нагрузка кадра, cursor — сколько байт уже прочитано.
// ok становится false, как только запрошенный кусок вылезает за size.
// Дальше методы всё равно возвращают нули, чтобы вызывающий код не ветвился
// на каждой строке: он один раз смотрит reader.ok в конце.
// Важно не читать «впрок» за пределами вектора: чужой пакет не должен ронять процесс.
struct Reader {
    const uint8_t* data = nullptr;
    std::size_t size = 0;
    std::size_t cursor = 0;
    bool ok = true;

    uint8_t u8()
    {
        if (cursor + 1 > size) {
            ok = false;
            return 0;
        }
        return data[cursor++];
    }

    uint16_t u16()
    {
        const uint16_t lo = u8();
        const uint16_t hi = u8();
        return static_cast<uint16_t>(lo | (hi << 8));
    }

    uint32_t u32()
    {
        uint32_t value = 0;
        for (int shift = 0; shift < 32; shift += 8)
            value |= static_cast<uint32_t>(u8()) << shift;
        return value;
    }

    float f32()
    {
        const uint32_t raw = u32();
        float value = 0.f;
        if (ok)
            std::memcpy(&value, &raw, sizeof(value));
        return value;
    }

    std::string str(std::size_t length)
    {
        if (!ok || cursor + length > size) {
            ok = false;
            return {};
        }
        std::string text(reinterpret_cast<const char*>(data + cursor), length);
        cursor += length;
        return text;
    }
};

}  // namespace

std::vector<uint8_t> frame(uint8_t type, const std::vector<uint8_t>& payload)
{
    std::vector<uint8_t> out;
    out.reserve(TCP_HEADER_SIZE + payload.size());
    out.push_back(type);
    // Длина — uint16, поэтому нагрузка длиннее 65535 байт в этот протокол не влезает.
    // Одна клетка в STATE — это 4+4+4+4+4+1+имя ≈ 21+ байт, еда — 12 байт.
    // Десятки клеток и 150 единиц еды укладываются в несколько килобайт,
    // так что усечения на практике нет. Если когда-нибудь появится, кадр
    // надо будет резать на части, а не молча кастовать size к uint16.
    putU16(out, static_cast<uint16_t>(payload.size()));
    out.insert(out.end(), payload.begin(), payload.end());
    return out;
}

std::vector<uint8_t> make_join(const std::string& name)
{
    const std::string clipped = name.substr(0, MAX_NAME_LEN);
    std::vector<uint8_t> payload;
    putU16(payload, static_cast<uint16_t>(clipped.size()));
    payload.insert(payload.end(), clipped.begin(), clipped.end());
    return frame(MSG_JOIN, payload);
}

std::vector<uint8_t> make_input(float x, float y)
{
    std::vector<uint8_t> payload;
    putF32(payload, x);
    putF32(payload, y);
    return frame(MSG_INPUT, payload);
}

std::vector<uint8_t> make_leave()
{
    return frame(MSG_LEAVE, {});
}

std::vector<uint8_t> make_split()
{
    return frame(MSG_SPLIT, {});
}

std::vector<uint8_t> make_welcome(uint32_t id, uint32_t token)
{
    std::vector<uint8_t> payload;
    putU32(payload, id);
    putU32(payload, token);
    return frame(MSG_WELCOME, payload);
}

std::vector<uint8_t> make_died(uint32_t id)
{
    std::vector<uint8_t> payload;
    putU32(payload, id);
    return frame(MSG_DIED, payload);
}

std::vector<uint8_t> make_state(const std::vector<PlayerState>& players,
                                const std::vector<FoodState>& food)
{
    std::vector<uint8_t> payload;
    putU16(payload, static_cast<uint16_t>(players.size()));
    for (const PlayerState& player : players) {
        putU32(payload, player.id);
        putF32(payload, player.x);
        putF32(payload, player.y);
        putF32(payload, player.radius);
        putU32(payload, player.score);
        putName(payload, player.name);
    }
    putU16(payload, static_cast<uint16_t>(food.size()));
    for (const FoodState& piece : food) {
        putU32(payload, piece.id);
        putF32(payload, piece.x);
        putF32(payload, piece.y);
    }
    return frame(MSG_STATE, payload);
}

std::vector<uint8_t> make_records_request()
{
    return frame(MSG_RECORDS, {});
}

std::vector<uint8_t> make_record_list(const std::vector<RecordEntry>& rows)
{
    std::vector<uint8_t> payload;
    putU16(payload, static_cast<uint16_t>(rows.size()));
    for (const RecordEntry& row : rows) {
        putName(payload, row.name);
        putU32(payload, row.score);
    }
    return frame(MSG_RECORD_LIST, payload);
}

bool parse_join(const std::vector<uint8_t>& payload, JoinMsg& out)
{
    if (payload.size() < JOIN_SIZE)
        return false;
    Reader reader{payload.data(), payload.size()};
    const uint16_t length = reader.u16();
    out.name = reader.str(length);
    return reader.ok;
}

bool parse_input(const std::vector<uint8_t>& payload, InputMsg& out)
{
    // Ровно 8 байт: лишний хвост считаем порчей пакета, а не «ещё одним полем».
    if (payload.size() != INPUT_SIZE)
        return false;
    Reader reader{payload.data(), payload.size()};
    out.x = reader.f32();
    out.y = reader.f32();
    return reader.ok;
}

bool parse_welcome(const std::vector<uint8_t>& payload, WelcomeMsg& out)
{
    if (payload.size() < 8)
        return false;
    Reader reader{payload.data(), payload.size()};
    out.id = reader.u32();
    out.token = reader.u32();
    return reader.ok;
}

bool parse_died(const std::vector<uint8_t>& payload, DiedMsg& out)
{
    if (payload.size() < 4)
        return false;
    Reader reader{payload.data(), payload.size()};
    out.id = reader.u32();
    return reader.ok;
}

bool parse_state(const std::vector<uint8_t>& payload, StateMsg& out)
{
    Reader reader{payload.data(), payload.size()};
    const uint16_t playerCount = reader.u16();
    if (!reader.ok)
        return false;

    out.players.clear();
    out.players.reserve(playerCount);
    for (uint16_t i = 0; i < playerCount; ++i) {
        PlayerState player;
        player.id = reader.u32();
        player.x = reader.f32();
        player.y = reader.f32();
        player.radius = reader.f32();
        player.score = reader.u32();
        const uint8_t nameLength = reader.u8();
        player.name = reader.str(nameLength);
        if (!reader.ok)
            return false;
        out.players.push_back(std::move(player));
    }

    const uint16_t foodCount = reader.u16();
    if (!reader.ok)
        return false;
    out.food.clear();
    out.food.reserve(foodCount);
    for (uint16_t i = 0; i < foodCount; ++i) {
        FoodState piece;
        piece.id = reader.u32();
        piece.x = reader.f32();
        piece.y = reader.f32();
        if (!reader.ok)
            return false;
        out.food.push_back(piece);
    }
    return true;
}

bool parse_record_list(const std::vector<uint8_t>& payload, RecordListMsg& out)
{
    Reader reader{payload.data(), payload.size()};
    const uint16_t count = reader.u16();
    if (!reader.ok)
        return false;
    out.rows.clear();
    out.rows.reserve(count);
    for (uint16_t i = 0; i < count; ++i) {
        RecordEntry row;
        const uint8_t nameLength = reader.u8();
        row.name = reader.str(nameLength);
        row.score = reader.u32();
        if (!reader.ok)
            return false;
        out.rows.push_back(std::move(row));
    }
    return true;
}

bool extractFrame(std::string& buffer, uint8_t& type, std::vector<uint8_t>& payload)
{
    // Меньше трёх байт — заголовка ещё нет. Это не ошибка, а «подожди следующий recv».
    // false здесь и ниже не стирает буфер: вызывающий допишет байты и позовёт снова.
    if (buffer.size() < TCP_HEADER_SIZE)
        return false;

    const auto* bytes = reinterpret_cast<const uint8_t*>(buffer.data());
    const uint16_t length = static_cast<uint16_t>(bytes[1] | (bytes[2] << 8));
    // Кадр ещё не доехал целиком. Буфер не трогаем.
    if (buffer.size() < TCP_HEADER_SIZE + length)
        return false;

    type = bytes[0];
    payload.assign(bytes + TCP_HEADER_SIZE, bytes + TCP_HEADER_SIZE + length);
    // Срезаем ровно один кадр с начала. Хвост — это уже следующий кадр или его
    // начало. erase с головы у string дорогой на больших буферах, но команд
    // за кадр окна мало, и учебный разбор важнее кольцевого буфера.
    buffer.erase(0, TCP_HEADER_SIZE + length);
    return true;
}

}  // namespace protocol
