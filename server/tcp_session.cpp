#include "tcp_session.h"

#include "protocol.h"

#include <random>

namespace {

std::mt19937& tokenRng()
{
    static std::mt19937 generator{std::random_device{}()};
    return generator;
}

}  // namespace

TcpSession::TcpSession(tcp::socket socket, UdpServer& udp, Game& game, Records& records)
    : socket_(std::move(socket)), udp_(udp), game_(game), records_(records)
{
}

void TcpSession::start()
{
    doReadHeader();
}

uint32_t TcpSession::makeToken()
{
    // Ноль зарезервирован как «жетона нет», поэтому распределение начинается с 1.
    std::uniform_int_distribution<uint32_t> distribution(1, 0xffffffffu);
    return distribution(tokenRng());
}

void TcpSession::close()
{
    if (closed_)
        return;
    closed_ = true;
    if (playerId_ != 0) {
        udp_.clear(playerId_);
        game_.leave(playerId_);
        playerId_ = 0;
    }
    queue_.clear();
    boost::system::error_code error;
    socket_.close(error);
}

void TcpSession::send(std::vector<uint8_t> data)
{
    if (closed_ || !socket_.is_open() || data.empty())
        return;
    queue_.push_back(std::make_shared<std::vector<uint8_t>>(std::move(data)));
    if (!writing_)
        doWrite();
}

void TcpSession::doWrite()
{
    // Пустая очередь снимает флаг. Следующий send() увидит writing_ == false
    // и сам запустит новую цепочку. Если забыть сбросить флаг, запись умрёт
    // навсегда: send() будет только копить векторы.
    if (closed_ || queue_.empty()) {
        writing_ = false;
        return;
    }
    writing_ = true;
    // Кадр остаётся в очереди до успеха. shared_ptr нужен ещё и колбэку:
    // async_write не копирует байты, он читает буфер позже, из потока asio.
    // Если оставить обычный vector на стеке, к моменту записи память уже чужая.
    auto buffer = queue_.front();
    auto self = shared_from_this();
    net::async_write(socket_, net::buffer(*buffer),
                     [self, buffer](boost::system::error_code error, std::size_t) {
                         if (error) {
                             self->close();
                             return;
                         }
                         if (!self->queue_.empty())
                             self->queue_.pop_front();
                         self->doWrite();
                     });
}

void TcpSession::doReadHeader()
{
    auto self = shared_from_this();
    net::async_read(socket_, net::buffer(header_, 3),
                    [self](boost::system::error_code error, std::size_t) {
                        if (error) {
                            self->close();
                            return;
                        }
                        const uint8_t type = self->header_[0];
                        const uint16_t length = static_cast<uint16_t>(self->header_[1] |
                                                                       (self->header_[2] << 8));
                        // Учебный протокол не ждёт мегабайтных команд. Длинный
                        // заголовок — повод закрыть сессию, а не выделять память.
                        if (length > 1024) {
                            self->close();
                            return;
                        }
                        self->doReadBody(type, length);
                    });
}

void TcpSession::handleJoin(const std::vector<uint8_t>& body)
{
    protocol::JoinMsg message;
    if (!protocol::parse_join(body, message))
        return;

    // Повторный JOIN — возрождение. Старую клетку убираем и выдаём новый жетон,
    // чтобы прежний UDP-адрес нельзя было использовать после смерти.
    if (playerId_ != 0) {
        game_.leave(playerId_);
        udp_.clear(playerId_);
    }
    playerId_ = game_.join(std::move(message.name), playerId_);
    token_ = makeToken();
    udp_.authorize(playerId_, token_);
    send(protocol::make_welcome(playerId_, token_));
}

void TcpSession::doReadBody(uint8_t type, uint16_t length)
{
    body_.resize(length);
    auto self = shared_from_this();
    auto onBody = [self, type](boost::system::error_code error, std::size_t) {
        if (error) {
            self->close();
            return;
        }

        if (type == protocol::MSG_JOIN) {
            self->handleJoin(self->body_);
        } else if (type == protocol::MSG_INPUT) {
            protocol::InputMsg message;
            if (self->playerId_ != 0 && protocol::parse_input(self->body_, message))
                self->game_.setTarget(self->playerId_, message.x, message.y);
        } else if (type == protocol::MSG_SPLIT) {
            if (self->playerId_ != 0)
                self->game_.split(self->playerId_);
        } else if (type == protocol::MSG_RECORDS) {
            // Запрос таблицы не требует игрока: меню рекордов ещё не в партии.
            self->send(protocol::make_record_list(self->records_.top()));
        } else if (type == protocol::MSG_LEAVE) {
            self->close();
            return;
        }

        self->doReadHeader();
    };

    // Пустая нагрузка (LEAVE, SPLIT, RECORDS) всё равно проходит через async_read:
    // для буфера нулевой длины операция завершается сразу.
    net::async_read(socket_, net::buffer(body_), onBody);
}
