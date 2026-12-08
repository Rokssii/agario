#pragma once

// Сетевой контракт клиента и сервера.
//
// Кадр TCP и UDP устроен одинаково и всегда в little-endian
// (младший байт числа идёт первым). Так пакет не зависит от того,
// какая машина его собрала: x86 и сетевой порядок байт здесь не путаются.
//
//   байт 0        тип сообщения (TcpMsgType)
//   байты 1..2    длина полезной нагрузки, uint16
//   дальше        сама нагрузка, ровно столько байт, сколько сказано в длине
//
// Пример кадра LEAVE: тип 3, длина 0. На проводе три байта: 03 00 00.
// Пример INPUT «стоять»: тип 2, длина 8, затем восемь нулевых байт двух float.
//
// TCP — поток, а не очередь сообщений. Два кадра могут приехать одним recv,
// а один кадр — двумя. Поэтому приёмщик копит байты и вызывает extractFrame,
// пока в буфере не останется неполный заголовок или неполный хвост.
// UDP-датаграмма наоборот самодостаточна: в ней лежит один или несколько
// целых кадров, и следующий пакет не продолжает предыдущий.
//
// Сервер — источник правды. Клиент не двигает клетки сам: он присылает
// направление и команды, а рисует то, что пришло в MSG_STATE.
//
// Раскладка нагрузки (уже без трёх байт заголовка):
//
//   JOIN         uint16 длина имени, затем байты имени в UTF-8.
//                Имя обрезается до MAX_NAME_LEN ещё на отправке.
//   INPUT        float32 x, float32 y. Это направление, не точка на карте.
//                Вектор почти единичный. (0, 0) — команда остановиться.
//   LEAVE        пусто. Сессия после него закрывается.
//   SPLIT        пусто. Сервер сам решает, можно ли делиться.
//   WELCOME      uint32 id, uint32 token. Меньше 8 байт — кадр бракованный.
//                token никогда не равен 0: ноль значит «жетона нет».
//   DIED         uint32 id съеденного игрока.
//   STATE        uint16 число клеток.
//                Повтор на каждую клетку: uint32 id, float x, float y,
//                float radius, uint32 score, uint8 длина имени, байты имени.
//                Затем uint16 число еды и повтор: uint32 id, float x, float y.
//                У одного игрока после деления несколько клеток с одним id.
//                score клетки — это radius^2 только этой клетки. Сумму по
//                игроку клиент собирает сам, когда рисует живой топ.
//   RECORDS      пусто. Можно слать до JOIN: меню рекордов ещё не в партии.
//   RECORD_LIST  uint16 число строк.
//                Повтор: uint8 длина имени, байты имени, uint32 очки.
//                Это постоянная таблица сервера, не живой топ партии.

#include <cstddef>
#include <cstdint>
#include <string>
#include <vector>

namespace protocol {

// Номера нельзя менять по отдельности: их пишут в байт кадра и клиент, и сервер.
enum TcpMsgType : uint8_t {
    MSG_JOIN = 1,         // клиент -> сервер: войти или возродиться
    MSG_INPUT = 2,        // клиент -> сервер: направление движения
    MSG_LEAVE = 3,        // клиент -> сервер: выйти
    MSG_WELCOME = 4,      // сервер -> клиент: id и секретный жетон UDP
    MSG_STATE = 5,        // сервер -> клиент: снимок мира (обычно по UDP)
    MSG_DIED = 6,         // сервер -> клиент: эту сессию съели
    MSG_SPLIT = 7,        // клиент -> сервер: разделить клетку
    MSG_RECORDS = 8,      // клиент -> сервер: отдать таблицу рекордов
    MSG_RECORD_LIST = 9,  // сервер -> клиент: строки таблицы
};

// Три байта заголовка: тип и uint16 длины. См. схему в начале файла.
constexpr std::size_t TCP_HEADER_SIZE = 3;
// В JOIN сначала идёт uint16 длины имени, поэтому короче двух байт пакет бракованный.
constexpr std::size_t JOIN_SIZE = 2;
// Два float32: направление по X и по Y.
constexpr std::size_t INPUT_SIZE = 8;
constexpr std::size_t MAX_NAME_LEN = 32;
// Сторона квадратного мира. Одинаковая константа не даёт клиенту и серверу
// разойтись в положении границы.
constexpr float WORLD_SIZE = 3000.0f;
// Радиус еды и в физике, и в отрисовке. Если нарисовать еду крупнее,
// игрок будет думать, что уже коснулся её, хотя сервер ещё не засчитал поедание.
constexpr float FOOD_RADIUS = 6.0f;

// Одна клетка игрока. У одного id в снимке может быть несколько таких записей:
// после деления это по-прежнему один игрок.
struct PlayerState {
    uint32_t id = 0;
    float x = 0.f;
    float y = 0.f;
    float radius = 0.f;
    uint32_t score = 0;
    std::string name;
};

struct FoodState {
    uint32_t id = 0;
    float x = 0.f;
    float y = 0.f;
};

struct JoinMsg {
    std::string name;
};
// x и y — уже нормированное направление, не координата курсора.
// Нулевой вектор означает «остановиться».
struct InputMsg {
    float x = 0.f;
    float y = 0.f;
};
// token знает только этот клиент. Без него чужой UDP-пакет не сможет
// подменить адрес, на который сервер шлёт снимки.
struct WelcomeMsg {
    uint32_t id = 0;
    uint32_t token = 0;
};
struct DiedMsg {
    uint32_t id = 0;
};
struct StateMsg {
    std::vector<PlayerState> players;
    std::vector<FoodState> food;
};
// Одна строка постоянной таблицы, а не живой топ текущей партии.
struct RecordEntry {
    std::string name;
    uint32_t score = 0;
};
struct RecordListMsg {
    std::vector<RecordEntry> rows;
};

// Упаковать тип и нагрузку в кадр с заголовком.
std::vector<uint8_t> frame(uint8_t type, const std::vector<uint8_t>& payload);

std::vector<uint8_t> make_join(const std::string& name);
std::vector<uint8_t> make_input(float x, float y);
std::vector<uint8_t> make_leave();
std::vector<uint8_t> make_split();
std::vector<uint8_t> make_welcome(uint32_t id, uint32_t token);
std::vector<uint8_t> make_died(uint32_t id);
std::vector<uint8_t> make_state(const std::vector<PlayerState>& players,
                                const std::vector<FoodState>& food);
std::vector<uint8_t> make_records_request();
std::vector<uint8_t> make_record_list(const std::vector<RecordEntry>& rows);

// parse_* возвращают false, если байт меньше, чем обещает формат.
// Сервер так отбрасывает битый пакет, не роняя процесс.
bool parse_join(const std::vector<uint8_t>& payload, JoinMsg& out);
bool parse_input(const std::vector<uint8_t>& payload, InputMsg& out);
bool parse_welcome(const std::vector<uint8_t>& payload, WelcomeMsg& out);
bool parse_died(const std::vector<uint8_t>& payload, DiedMsg& out);
bool parse_state(const std::vector<uint8_t>& payload, StateMsg& out);
bool parse_record_list(const std::vector<uint8_t>& payload, RecordListMsg& out);

// Забрать из буфера один целый кадр. Если байт пока не хватает, вернуть false
// и оставить буфер как был: вызывающий дочитает сокет и попробует снова.
// Буфер — string, потому что TCP-поток у SFML приходит байтами char.
// Длина хранится явно, поэтому нули внутри кадра строку не обрезают.
bool extractFrame(std::string& buffer, uint8_t& type, std::vector<uint8_t>& payload);

}  // namespace protocol
