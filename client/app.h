#pragma once

// Окно, меню и игровой цикл.
//
// Экраны: главное меню, подключение, настройки, рекорды, партия.
// Сеть и правила мира сюда не входят: их делают Client и сервер.
// App только решает, какой экран рисовать и какую команду отправить.
//
// Пока экран не Game, сокет молчит и рисуется оболочка меню (drawShell).
// «Подключиться» делает connect и сразу JOIN, затем переключает экран.
// WELCOME приходит уже внутри партии: до него m_myId равен 0 и мышь не шлётся.
//
// В партии каждый кадр окна, по порядку:
//   1. Забрать всё, что уже лежит в TCP (WELCOME или DIED).
//   2. Если жетон есть, игрок жив и hello ещё не принят сокетом — послать 8 байт UDP.
//   3. Забрать UDP-снимки и отдать их WorldView.
//   4. Не чаще чем раз в 50 мс отправить направление мыши.
//   5. Нарисовать мир.
// Обрыв сокета или NetError возвращают в главное меню с текстом ошибки.
// Окно при этом не закрывается: игрок может поправить адрес и войти снова.
//
// Смерть не рвёт TCP. Пробел шлёт новый JOIN тем же сокетом. Сервер ответит
// новым WELCOME и новым жетоном, m_udpRegistered сбросится, hello уйдёт заново.
// Пока игрок мёртв, направление не отправляется: клетки на сервере уже нет,
// а пакеты только занимали бы канал.
//
// Имя и адрес хранятся как UTF-8 в std::string. SFML отдаёт символ клавиатуры
// кодом Unicode (char32_t). appendCodepoint собирает один код в 1–4 байта,
// popCodepoint снимает последний символ целиком. Если стирать по одному байту,
// Backspace посреди «Игрок» разрежет многобайтную букву и протокол получит мусор.

#include <SFML/Graphics.hpp>

#include <cstdint>
#include <string>
#include <vector>

#include "client.h"
#include "i18n.h"
#include "protocol.h"
#include "settings.h"
#include "theme.h"
#include "world_view.h"

class App {
public:
    explicit App(Settings settings);
    ~App();
    void run();

private:
    enum class Screen { Main, Connect, Settings, Records, Game };
    enum class Action { Play, Records, SettingsMenu, Quit, Back, Connect, Refresh, Language, Theme };

    struct Button {
        sf::FloatRect box;
        Action action;
        std::string label;
    };

    void handleEvent(const sf::Event& event);
    void handleMenuEvent(const sf::Event& event);
    void handleGameEvent(const sf::Event& event);
    void activate(Action action);
    void tryConnect();
    void refreshRecords();
    void returnToMenu(const std::string& error);
    void rememberFields();
    void handleTcp(const Message& message);
    void handleUdp(const Message& message);
    void updateInput();
    void drawGame();
    void drawShell();
    void loadFont();
    void editFocused(char32_t unicode);
    void eraseFocused();

    const theme::Palette& colors() const;
    const char* tr(i18n::Id id) const;
    std::string explain(const NetError& error) const;
    std::vector<Button> buttons() const;
    sf::FloatRect fieldBox(int index) const;
    sf::FloatRect backButton() const;

    Settings m_settings;
    Client m_client;
    std::string m_name;
    sf::RenderWindow m_window;
    WorldView m_view;
    sf::Font m_font;
    bool m_fontOk = false;

    Screen m_screen = Screen::Main;
    int m_menuIndex = 0;
    int m_field = 0;
    std::string m_error;
    std::vector<protocol::RecordEntry> m_records;

    uint32_t m_myId = 0;
    uint32_t m_token = 0;
    bool m_udpRegistered = false;
    bool m_died = false;
    bool m_holdingStill = true;
    sf::Clock m_inputTimer;
};
