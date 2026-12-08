// Учебная проверка протокола без сети, сервера и SFML.
//
// Каждый сценарий собирает кадр make_* и тут же разбирает его parse_*.
// Так ловится рассинхрон упаковки и распаковки: забытый байт длины, другой
// порядок полей, слишком короткий WELCOME. Сеть здесь только мешала бы:
// ошибка сокета неотличима от ошибки формата.
//
// roundTripFrame дополнительно прогоняет байты через extractFrame, как это
// делает приёмщик TCP. После одного целого кадра буфер обязан опустеть.
// Если заголовок длины врёт, extractFrame либо оставит байты, либо прочитает
// не тот тип, и expect это напечатает.
//
// g_failures копится, а не прерывает тест на первой ошибке. Иначе за одним
// сломанным JOIN не было бы видно, живы ли STATE и таблица рекордов.
// Ненулевой счётчик — код возврата 1, ноль — строка "protocol_test ok".

#include "protocol.h"

#include <cmath>
#include <cstdlib>
#include <iostream>
#include <string>

namespace {

int g_failures = 0;

void expect(bool condition, const char* what)
{
    if (condition)
        return;
    std::cerr << "FAIL: " << what << '\n';
    ++g_failures;
}

void roundTripFrame(const std::vector<uint8_t>& packet, uint8_t type)
{
    std::string buffer(packet.begin(), packet.end());
    uint8_t parsedType = 0;
    std::vector<uint8_t> payload;
    expect(protocol::extractFrame(buffer, parsedType, payload), "кадр извлекается целиком");
    expect(buffer.empty(), "после одного кадра буфер пуст");
    expect(parsedType == type, "тип кадра совпал");
}

}  // namespace

int main()
{
    {
        const auto packet = protocol::make_join("Игрок");
        roundTripFrame(packet, protocol::MSG_JOIN);
        std::string buffer(packet.begin(), packet.end());
        uint8_t type = 0;
        std::vector<uint8_t> payload;
        protocol::extractFrame(buffer, type, payload);
        protocol::JoinMsg message;
        expect(protocol::parse_join(payload, message), "JOIN разбирается");
        expect(message.name == "Игрок", "имя JOIN сохранилось");
    }

    {
        const auto packet = protocol::make_input(0.f, -1.f);
        roundTripFrame(packet, protocol::MSG_INPUT);
        std::string buffer(packet.begin(), packet.end());
        uint8_t type = 0;
        std::vector<uint8_t> payload;
        protocol::extractFrame(buffer, type, payload);
        protocol::InputMsg message;
        expect(protocol::parse_input(payload, message), "INPUT разбирается");
        expect(message.x == 0.f && message.y == -1.f, "нулевое направление — это остановка");
    }

    {
        const auto packet = protocol::make_welcome(7, 99);
        roundTripFrame(packet, protocol::MSG_WELCOME);
        std::string buffer(packet.begin(), packet.end());
        uint8_t type = 0;
        std::vector<uint8_t> payload;
        protocol::extractFrame(buffer, type, payload);
        protocol::WelcomeMsg message;
        expect(protocol::parse_welcome(payload, message), "WELCOME разбирается");
        expect(message.id == 7 && message.token == 99, "id и жетон на месте");
        expect(!protocol::parse_welcome(std::vector<uint8_t>{1, 2, 3, 4}, message),
               "короткий WELCOME без жетона отвергается");
    }

    {
        protocol::PlayerState player;
        player.id = 3;
        player.x = 10.f;
        player.y = 20.f;
        player.radius = protocol::FOOD_RADIUS;
        player.score = 36;
        player.name = "A";
        protocol::FoodState food;
        food.id = 1;
        food.x = 5.f;
        food.y = 6.f;
        const auto packet = protocol::make_state({player}, {food});
        roundTripFrame(packet, protocol::MSG_STATE);
        std::string buffer(packet.begin(), packet.end());
        uint8_t type = 0;
        std::vector<uint8_t> payload;
        protocol::extractFrame(buffer, type, payload);
        protocol::StateMsg state;
        expect(protocol::parse_state(payload, state), "STATE разбирается");
        expect(state.players.size() == 1 && state.food.size() == 1, "в снимке одна клетка и одна еда");
        expect(std::fabs(state.players[0].radius - protocol::FOOD_RADIUS) < 0.001f, "радиус доехал");
    }

    {
        const auto packet = protocol::make_record_list({{"Ann", 100}, {"Bob", 40}});
        roundTripFrame(packet, protocol::MSG_RECORD_LIST);
        std::string buffer(packet.begin(), packet.end());
        uint8_t type = 0;
        std::vector<uint8_t> payload;
        protocol::extractFrame(buffer, type, payload);
        protocol::RecordListMsg list;
        expect(protocol::parse_record_list(payload, list), "таблица рекордов разбирается");
        expect(list.rows.size() == 2 && list.rows[0].score == 100 && list.rows[1].name == "Bob",
               "строки рекордов совпали");
    }

    roundTripFrame(protocol::make_records_request(), protocol::MSG_RECORDS);
    roundTripFrame(protocol::make_split(), protocol::MSG_SPLIT);
    roundTripFrame(protocol::make_leave(), protocol::MSG_LEAVE);

    if (g_failures != 0) {
        std::cerr << g_failures << " checks failed\n";
        return 1;
    }
    std::cout << "protocol_test ok\n";
    return 0;
}
