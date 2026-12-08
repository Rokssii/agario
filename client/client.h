#pragma once

// TCP/UDP-клиент без окна.
//
// Окно и меню живут в App. Этот класс только соединяется, шлёт кадры протокола
// и забирает уже разобранные сообщения. Так сетевые ошибки можно показать
// в интерфейсе, не смешивая их с рисованием.
//
// TCP после connect переводится в неблокирующий режим. receive() в кадре окна
// забирает столько, сколько уже пришло, и сразу возвращает управление.
// Блокирующий сокет ждал бы следующий байт и заморозил бы меню и мышь.
// Пока данных нет, SFML отвечает NotReady — это не обрыв.
// Обрыв, ошибка и Status::Disconnected сбрасывают m_connected. App видит флаг
// на следующем кадре и возвращает игрока в меню.
//
// Недочитанный TCP копится в m_buffer. Кадр может приехать кусками, поэтому
// extractFrame вызывается в цикле и при нехватке байт оставляет хвост на потом.
// UDP-датаграммы в этот буфер не дописываются: у них своя граница пакета.
//
// requestRecords открывает отдельное короткое соединение без JOIN, шлёт
// MSG_RECORDS и ждёт MSG_RECORD_LIST не дольше 3 секунд. Сервер закрывает
// молчащую сессию через 10 секунд, так что ожидание укладывается в таймаут.
// Пока функция крутит свой цикл со sleep, окно не перерисовывается само:
// App перед вызовом один раз рисует «Загрузка...».

#include <SFML/Network.hpp>

#include <cstdint>
#include <exception>
#include <optional>
#include <string>
#include <vector>

#include "protocol.h"

struct Message {
    uint8_t type = 0;
    std::vector<uint8_t> payload;
};

// Код ошибки стабилен, текст к нему подбирает интерфейс на нужном языке.
// detail — нейтральная добавка вроде «127.0.0.1:9002», её переводить не нужно.
class NetError : public std::runtime_error {
public:
    enum class Code { Resolve, Unreachable, Timeout, Send };

    NetError(Code code, std::string detail)
        : std::runtime_error(detail), code(code), detail(std::move(detail)) {}

    Code code;
    std::string detail;
};

class Client {
public:
    Client(const std::string& host, unsigned short tcpPort, unsigned short udpPort);
    ~Client();

    // Куда подключаться в следующий раз. Вызывается с экрана выбора сервера.
    void setServer(const std::string& host, unsigned short tcpPort, unsigned short udpPort);
    void connect();
    void disconnect();

    void send(const std::vector<uint8_t>& frame);
    void sendJoin(const std::string& name);
    void sendInput(float x, float y);
    void sendSplit();
    // id + жетон из MSG_WELCOME. Без жетона сервер адрес не запомнит.
    // false — пакет не ушёл, вызывающий должен повторить попытку.
    bool sendUdpHello(uint32_t id, uint32_t token);

    std::vector<Message> receive();
    std::vector<Message> receiveUdp();

    // Короткое соединение только ради таблицы: JOIN не отправляется.
    std::vector<protocol::RecordEntry> requestRecords();

    bool isConnected() const;

private:
    void pollTcp();

    std::string m_host;
    unsigned short m_tcpPort;
    unsigned short m_udpPort;
    std::optional<sf::IpAddress> m_address;
    sf::TcpSocket m_socket;
    sf::UdpSocket m_udpSocket;
    std::string m_buffer;
    char m_udpBuf[65536]{};
    bool m_connected;
};
