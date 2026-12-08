#include "app.h"

#include <algorithm>
#include <cmath>
#include <utility>

namespace {

constexpr float kFormW = 480.f;
constexpr float kBoxH = 42.f;
constexpr float kRowStep = 76.f;
constexpr int kFieldCount = 4;

sf::String utf8(const std::string& text)
{
    return sf::String::fromUtf8(text.begin(), text.end());
}

// SFML отдаёт нажатую клавишу одним числом Unicode (char32_t).
// Поле ввода и протокол хранят имя как UTF-8: цепочку байт в std::string.
// Функция дописывает в эту цепочку байты ровно одного символа.
//
// Чем больше код, тем больше байт он занимает:
//   0..127        — 1 байт  (латиница, цифры): байт равен самому коду;
//   128..2047     — 2 байта (сюда входит вся кириллица);
//   2048..65535   — 3 байта (например «€»);
//   65536 и выше  — 4 байта (например эмодзи).
//
// Разбор буквы «И». Её код U+0418 = 1048, в двоичной записи 100 0001 1000.
// Это меньше 2048, значит байтов два. Код режется на старшие 5 бит и младшие 6.
// Перед кусками ставятся метки, по которым потом видно начало символа и хвост:
//
//   код:              10000  011000
//   метка:            110    10
//   готовый байт:     11010000  10011000
//                     = 0xD0    = 0x98
//
// В строке лежат байты D0 98, а не один char с буквой «И».
// Хвост всегда начинается с битов 10. popCodepoint с конца строки ищет байт,
// который с них не начинается: это и есть первый байт последнего символа.

// Младшие 6 бит: 0011 1111. Столько бит кода помещается в байт-хвост.
constexpr char32_t kUtf8Chunk = 0x3F;

// Байт-хвост вида 10xxxxxx. shift говорит, какой кусок кода брать:
// 0 — самые младшие 6 бит, 6 — следующие, 12 — ещё старше.
char utf8Tail(char32_t codepoint, int shift)
{
    const char32_t chunk = (codepoint >> shift) & kUtf8Chunk;
    return static_cast<char>(0x80 | chunk);
}

void appendCodepoint(std::string& out, char32_t codepoint)
{
    if (codepoint < 0x80) {
        out.push_back(static_cast<char>(codepoint));
        return;
    }

    if (codepoint < 0x800) {
        // 11 бит кода: 5 старших в первом байте, 6 младших в хвосте.
        // Метка первого байта — 110xxxxx, в коде это маска 0xC0.
        const char32_t head = codepoint >> 6;
        out.push_back(static_cast<char>(0xC0 | head));
        out.push_back(utf8Tail(codepoint, 0));
        return;
    }

    if (codepoint < 0x10000) {
        // 16 бит: 4 + 6 + 6. Метка первого байта — 1110xxxx (маска 0xE0).
        const char32_t head = codepoint >> 12;
        out.push_back(static_cast<char>(0xE0 | head));
        out.push_back(utf8Tail(codepoint, 6));
        out.push_back(utf8Tail(codepoint, 0));
        return;
    }

    // 21 бит: 3 + 6 + 6 + 6. Метка первого байта — 11110xxx (маска 0xF0).
    const char32_t head = codepoint >> 18;
    out.push_back(static_cast<char>(0xF0 | head));
    out.push_back(utf8Tail(codepoint, 12));
    out.push_back(utf8Tail(codepoint, 6));
    out.push_back(utf8Tail(codepoint, 0));
}

void popCodepoint(std::string& text)
{
    if (text.empty())
        return;
    // «И» в строке — это два байта D0 98. 0x98 начинается с битов 10, это хвост.
    // 0xD0 начинается с 110, это начало символа. Идём с конца и пропускаем хвосты,
    // пока байт не перестанет совпадать с маской 10xxxxxx (в коде это & 0xC0 == 0x80).
    // Стираем от найденного начала и до конца: буква уходит целиком, а не один байт.
    std::size_t index = text.size() - 1;
    while (index > 0 && (static_cast<unsigned char>(text[index]) & 0xC0) == 0x80)
        --index;
    text.erase(index);
}

std::string trim(std::string text)
{
    while (!text.empty() && (text.front() == ' ' || text.front() == '\t'))
        text.erase(text.begin());
    while (!text.empty() && (text.back() == ' ' || text.back() == '\t'))
        text.pop_back();
    return text;
}

sf::FloatRect centered(float windowWidth, float y, float width, float height)
{
    return {{(windowWidth - width) * 0.5f, y}, {width, height}};
}

// Битый порт в файле настроек не должен мешать открыть меню.
unsigned short readPort(const std::string& text, unsigned short fallback)
{
    try {
        const unsigned long value = std::stoul(text);
        if (value < 1 || value > 65535)
            return fallback;
        return static_cast<unsigned short>(value);
    } catch (...) {
        return fallback;
    }
}

}  // namespace

App::App(Settings settings)
    : m_settings(std::move(settings)),
      m_client(m_settings.host, readPort(m_settings.tcp, 9002), readPort(m_settings.udp, 9003)),
      m_name(m_settings.name)
{
    m_window.create(sf::VideoMode({1200, 675}), "Agario");
    m_window.setVerticalSyncEnabled(true);
    loadFont();
}

App::~App()
{
    if (m_client.isConnected()) {
        try {
            m_client.send(protocol::make_leave());
        } catch (...) {
            // Выход не должен падать из-за уже закрытого сокета.
        }
    }
    m_settings.save(settingsFilePath());
}

void App::loadFont()
{
    const char* candidates[] = {
        "C:/Windows/Fonts/arial.ttf",
        "/usr/share/fonts/truetype/dejavu/DejaVuSans.ttf",
        "/usr/share/fonts/TTF/DejaVuSans.ttf",
    };
    for (const char* path : candidates) {
        if (m_font.openFromFile(path)) {
            m_fontOk = true;
            return;
        }
    }
}

const theme::Palette& App::colors() const
{
    return theme::palette(m_settings.theme);
}

const char* App::tr(i18n::Id id) const
{
    return i18n::text(m_settings.lang, id);
}

std::string App::explain(const NetError& error) const
{
    i18n::Id id = i18n::Id::SendFailed;
    switch (error.code) {
        case NetError::Code::Resolve: id = i18n::Id::ResolveFailed; break;
        case NetError::Code::Unreachable: id = i18n::Id::ServerDown; break;
        case NetError::Code::Timeout: id = i18n::Id::Timeout; break;
        case NetError::Code::Send: id = i18n::Id::SendFailed; break;
    }
    std::string message = tr(id);
    if (!error.detail.empty())
        message += " (" + error.detail + ")";
    return message;
}

void App::rememberFields()
{
    m_settings.save(settingsFilePath());
}

sf::FloatRect App::fieldBox(int index) const
{
    const sf::Vector2f origin((m_window.getSize().x - kFormW) * 0.5f, 168.f);
    return {origin + sf::Vector2f(0.f, static_cast<float>(index) * kRowStep), {kFormW, kBoxH}};
}

sf::FloatRect App::backButton() const
{
    return {{24.f, 24.f}, {150.f, 40.f}};
}

std::vector<App::Button> App::buttons() const
{
    std::vector<Button> list;
    const float width = static_cast<float>(m_window.getSize().x);
    auto add = [&](float y, float w, float h, Action action, std::string label) {
        list.push_back(Button{centered(width, y, w, h), action, std::move(label)});
    };

    if (m_screen == Screen::Main) {
        const Action actions[] = {Action::Play, Action::Records, Action::SettingsMenu, Action::Quit};
        const i18n::Id labels[] = {i18n::Id::Play, i18n::Id::Records, i18n::Id::Settings, i18n::Id::Quit};
        for (int i = 0; i < 4; ++i)
            add(200.f + static_cast<float>(i) * 72.f, 360.f, 56.f, actions[i], tr(labels[i]));
    } else if (m_screen == Screen::Settings) {
        const std::string language = std::string(tr(i18n::Id::Language)) + ": " +
                                     (m_settings.lang == i18n::Lang::Ru ? "Русский" : "English");
        const std::string themeName = std::string(tr(i18n::Id::Theme)) + ": " +
                                      tr(m_settings.theme == theme::Id::Light ? i18n::Id::ThemeLight
                                                                              : i18n::Id::ThemeDark);
        add(220.f, 420.f, 56.f, Action::Language, language);
        add(300.f, 420.f, 56.f, Action::Theme, themeName);
    } else if (m_screen == Screen::Records) {
        add(560.f, 280.f, 52.f, Action::Refresh, tr(i18n::Id::Refresh));
    } else if (m_screen == Screen::Connect) {
        const sf::FloatRect last = fieldBox(kFieldCount - 1);
        list.push_back(Button{{ {last.position.x, last.position.y + last.size.y + 28.f}, {kFormW, 48.f} },
                               Action::Connect, tr(i18n::Id::Connect)});
    }

    if (m_screen != Screen::Main && m_screen != Screen::Game)
        list.push_back(Button{backButton(), Action::Back, tr(i18n::Id::Back)});
    return list;
}

void App::run()
{
    // pollEvent забирает ввод, не блокируя кадр. Если событий нет, цикл
    // сразу идёт рисовать. Блокирующий waitEvent заморозил бы и сеть, и мышь.
    while (m_window.isOpen()) {
        while (const std::optional event = m_window.pollEvent())
            handleEvent(*event);

        if (m_screen != Screen::Game) {
            drawShell();
            continue;
        }

        if (!m_client.isConnected()) {
            returnToMenu(tr(i18n::Id::ConnectionLost));
            drawShell();
            continue;
        }

        try {
            for (const Message& message : m_client.receive())
                handleTcp(message);
            if (!m_client.isConnected()) {
                returnToMenu(tr(i18n::Id::ConnectionLost));
                drawShell();
                continue;
            }

            // Жетон есть только после WELCOME. Пока игрок мёртв, hello не шлём:
            // сервер всё равно не возрождает клетку до нового JOIN.
            if (m_myId != 0 && m_token != 0 && !m_died && !m_udpRegistered)
                m_udpRegistered = m_client.sendUdpHello(m_myId, m_token);

            for (const Message& message : m_client.receiveUdp())
                handleUdp(message);

            if (m_inputTimer.getElapsedTime() >= sf::milliseconds(50)) {
                m_inputTimer.restart();
                updateInput();
            }

            m_view.update(m_myId, float(m_window.getSize().y) / float(m_window.getSize().x));
        } catch (const NetError& error) {
            returnToMenu(explain(error));
            drawShell();
            continue;
        } catch (const std::exception& error) {
            returnToMenu(error.what());
            drawShell();
            continue;
        }

        drawGame();
    }
}

void App::handleEvent(const sf::Event& event)
{
    if (event.is<sf::Event::Closed>()) {
        m_window.close();
        return;
    }
    if (m_screen == Screen::Game)
        handleGameEvent(event);
    else
        handleMenuEvent(event);
}

void App::handleMenuEvent(const sf::Event& event)
{
    // Список кнопок собирается заново из текущего экрана и языка.
    // Индекс клавиатуры указывает в этот список, поэтому после смены экрана
    // activate() обнуляет m_menuIndex: старый номер мог бы смотреть мимо массива.
    const auto list = buttons();
    if (const auto* key = event.getIf<sf::Event::KeyPressed>()) {
        if (key->code == sf::Keyboard::Key::Escape) {
            if (m_screen == Screen::Main)
                m_window.close();
            else
                activate(Action::Back);
            return;
        }
        if (m_screen == Screen::Connect) {
            if (key->code == sf::Keyboard::Key::Enter)
                tryConnect();
            else if (key->code == sf::Keyboard::Key::Tab)
                m_field = (m_field + (key->shift ? kFieldCount - 1 : 1)) % kFieldCount;
            else if (key->code == sf::Keyboard::Key::Backspace)
                eraseFocused();
            return;
        }
        if (key->code == sf::Keyboard::Key::Up)
            m_menuIndex = std::max(0, m_menuIndex - 1);
        else if (key->code == sf::Keyboard::Key::Down)
            m_menuIndex = std::min(static_cast<int>(list.size()) - 1, m_menuIndex + 1);
        else if (key->code == sf::Keyboard::Key::Enter && m_menuIndex >= 0 &&
                 m_menuIndex < static_cast<int>(list.size()))
            activate(list[static_cast<std::size_t>(m_menuIndex)].action);
        return;
    }

    if (m_screen == Screen::Connect) {
        if (const auto* text = event.getIf<sf::Event::TextEntered>())
            editFocused(text->unicode);
    }

    if (const auto* mouse = event.getIf<sf::Event::MouseButtonPressed>()) {
        if (mouse->button != sf::Mouse::Button::Left)
            return;
        const sf::Vector2f point(mouse->position);
        if (m_screen == Screen::Connect) {
            for (int i = 0; i < kFieldCount; ++i) {
                if (fieldBox(i).contains(point)) {
                    m_field = i;
                    return;
                }
            }
        }
        for (std::size_t i = 0; i < list.size(); ++i) {
            if (!list[i].box.contains(point))
                continue;
            m_menuIndex = static_cast<int>(i);
            activate(list[i].action);
            return;
        }
    }
}

void App::handleGameEvent(const sf::Event& event)
{
    const auto* key = event.getIf<sf::Event::KeyPressed>();
    if (!key)
        return;
    try {
        if (key->code == sf::Keyboard::Key::Escape) {
            returnToMenu("");
        } else if (key->code == sf::Keyboard::Key::Space) {
            if (m_died) {
                m_client.sendJoin(m_name);
                m_udpRegistered = false;
                m_holdingStill = true;
            } else if (m_myId != 0) {
                m_client.sendSplit();
            }
        }
    } catch (const NetError& error) {
        returnToMenu(explain(error));
    }
}

void App::activate(Action action)
{
    switch (action) {
        case Action::Play:
            m_screen = Screen::Connect;
            m_error.clear();
            m_menuIndex = 0;
            break;
        case Action::Records:
            m_screen = Screen::Records;
            m_error.clear();
            m_menuIndex = 0;
            break;
        case Action::SettingsMenu:
            m_screen = Screen::Settings;
            m_menuIndex = 0;
            break;
        case Action::Quit:
            m_window.close();
            break;
        case Action::Back:
            rememberFields();
            m_screen = Screen::Main;
            m_error.clear();
            m_menuIndex = 0;
            break;
        case Action::Connect:
            tryConnect();
            break;
        case Action::Refresh:
            refreshRecords();
            break;
        case Action::Language:
            m_settings.lang = i18n::toggle(m_settings.lang);
            rememberFields();
            break;
        case Action::Theme:
            m_settings.theme = theme::toggle(m_settings.theme);
            rememberFields();
            break;
    }
}

void App::editFocused(char32_t unicode)
{
    if (unicode < 32 || unicode == 127)
        return;
    std::string* fields[] = {&m_settings.host, &m_settings.tcp, &m_settings.udp, &m_settings.name};
    const bool digits = m_field == 1 || m_field == 2;
    const std::size_t maxLen = m_field == 3 ? protocol::MAX_NAME_LEN : (digits ? 5 : 253);
    std::string& value = *fields[m_field];
    if (digits && (unicode < U'0' || unicode > U'9'))
        return;
    if (value.size() >= maxLen)
        return;
    appendCodepoint(value, unicode);
}

void App::eraseFocused()
{
    std::string* fields[] = {&m_settings.host, &m_settings.tcp, &m_settings.udp, &m_settings.name};
    popCodepoint(*fields[m_field]);
}

void App::tryConnect()
{
    // Соединение синхронное и с таймаутом 5 секунд внутри Client::connect.
    // Перед ним рисуем «Подключение...», иначе окно замрёт без объяснения.
    // Неудача не меняет экран: игрок остаётся на форме и видит текст ошибки.
    // Удача переводит в Game ещё до WELCOME. id и жетон придут следующим кадром.
    const std::string host = trim(m_settings.host);
    const std::string name = trim(m_settings.name);
    if (host.empty()) {
        m_error = tr(i18n::Id::HostEmpty);
        return;
    }
    if (m_settings.tcp.empty() || m_settings.udp.empty()) {
        m_error = tr(i18n::Id::PortInvalid);
        return;
    }

    unsigned long tcp = 0;
    unsigned long udp = 0;
    try {
        tcp = std::stoul(m_settings.tcp);
        udp = std::stoul(m_settings.udp);
    } catch (...) {
        m_error = tr(i18n::Id::PortInvalid);
        return;
    }
    if (tcp < 1 || tcp > 65535 || udp < 1 || udp > 65535) {
        m_error = tr(i18n::Id::PortInvalid);
        return;
    }

    m_error = tr(i18n::Id::Connecting);
    drawShell();

    try {
        m_client.setServer(host, static_cast<unsigned short>(tcp), static_cast<unsigned short>(udp));
        m_client.connect();
        m_name = name.empty() ? "Player" : name;
        m_settings.host = host;
        m_settings.name = m_name;
        rememberFields();
        m_client.sendJoin(m_name);
    } catch (const NetError& error) {
        m_client.disconnect();
        m_error = explain(error);
        return;
    }

    m_screen = Screen::Game;
    m_myId = 0;
    m_token = 0;
    m_udpRegistered = false;
    m_died = false;
    m_holdingStill = true;
    m_error.clear();
    m_inputTimer.restart();
}

void App::refreshRecords()
{
    const std::string host = trim(m_settings.host);
    unsigned long tcp = 0;
    unsigned long udp = 0;
    try {
        tcp = std::stoul(m_settings.tcp);
        udp = std::stoul(m_settings.udp);
    } catch (...) {
        m_error = tr(i18n::Id::PortInvalid);
        return;
    }
    if (host.empty() || tcp < 1 || tcp > 65535 || udp < 1 || udp > 65535) {
        m_error = tr(i18n::Id::PortInvalid);
        return;
    }

    m_error = tr(i18n::Id::Loading);
    drawShell();
    try {
        m_client.setServer(host, static_cast<unsigned short>(tcp), static_cast<unsigned short>(udp));
        m_records = m_client.requestRecords();
        // Пустая таблица — не ошибка: подсказку на экране уже рисует RecordsHint.
        m_error.clear();
    } catch (const NetError& error) {
        m_error = explain(error);
    }
}

void App::returnToMenu(const std::string& error)
{
    if (m_client.isConnected()) {
        try {
            m_client.send(protocol::make_leave());
        } catch (...) {
        }
    }
    m_client.disconnect();
    m_screen = Screen::Main;
    m_myId = 0;
    m_token = 0;
    m_udpRegistered = false;
    m_died = false;
    m_error = error;
    m_menuIndex = 0;
}

void App::handleTcp(const Message& message)
{
    // Из TCP в партии нужны только WELCOME и DIED. Снимки приходят по UDP
    // и разбираются в handleUdp. Чужой тип не ошибка: протокол можно расширять,
    // старый клиент просто пропустит незнакомый кадр.
    switch (message.type) {
        case protocol::MSG_WELCOME: {
            protocol::WelcomeMsg welcome;
            if (!protocol::parse_welcome(message.payload, welcome))
                break;
            // Новый жетон (каждый JOIN выдаёт свой) делает старый UDP-адрес
            // на сервере недействительным. Сбрасываем флаг, и следующий кадр
            // отправит hello ещё раз. Первое WELCOME сравнивает нули с реальными
            // числами и тоже сбрасывает флаг — hello уйдёт один раз после входа.
            if (welcome.id != m_myId || welcome.token != m_token)
                m_udpRegistered = false;
            m_myId = welcome.id;
            m_token = welcome.token;
            m_died = false;
            break;
        }
        case protocol::MSG_DIED:
            // Сервер клетку не возрождает. Экран смерти висит, пока игрок
            // сам не нажмёт пробел и не пришлёт новый JOIN.
            m_died = true;
            m_udpRegistered = false;
            break;
        default:
            break;
    }
}

void App::handleUdp(const Message& message)
{
    if (message.type != protocol::MSG_STATE)
        return;
    protocol::StateMsg state;
    if (protocol::parse_state(message.payload, state))
        m_view.pushSnapshot(state);
}

void App::updateInput()
{
    // До WELCOME своего id ещё нет: слать направление некому.
    // После DIED клетки на сервере нет, пакеты только шумели бы в TCP.
    if (m_myId == 0 || m_died)
        return;

    const sf::Vector2i mouse = sf::Mouse::getPosition(m_window);
    const sf::Vector2f center(float(m_window.getSize().x) / 2.f, float(m_window.getSize().y) / 2.f);
    const sf::Vector2f delta = sf::Vector2f(mouse) - center;
    const float length = std::sqrt(delta.x * delta.x + delta.y * delta.y);
    // Мёртвая зона в центре. По TCP достаточно одного нулевого пакета:
    // поток не теряет кадры, повторять остановку каждый тик не нужно.
    if (length < 5.f) {
        if (!m_holdingStill) {
            m_client.sendInput(0.f, 0.f);
            m_holdingStill = true;
        }
        return;
    }
    m_holdingStill = false;
    m_client.sendInput(delta.x / length, delta.y / length);
}

void App::drawGame()
{
    m_window.clear(colors().windowBg);
    m_view.draw(m_window, m_died, colors(), utf8(tr(i18n::Id::Died)));
    m_window.display();
}

void App::drawShell()
{
    m_window.setView(m_window.getDefaultView());
    m_window.clear(colors().windowBg);

    auto paintButton = [&](const Button& button, bool selected) {
        sf::RectangleShape shape(button.box.size);
        shape.setPosition(button.box.position);
        const bool primary = button.action == Action::Connect || button.action == Action::Play;
        shape.setFillColor(primary ? colors().buttonPrimary
                                   : (selected ? colors().buttonHover : colors().button));
        m_window.draw(shape);
        if (!m_fontOk)
            return;
        sf::Text label(m_font, utf8(button.label), 24);
        label.setFillColor(primary ? sf::Color::White : colors().text);
        const auto bounds = label.getLocalBounds();
        label.setOrigin(bounds.position + bounds.size / 2.f);
        label.setPosition(button.box.position + button.box.size / 2.f);
        m_window.draw(label);
    };

    if (m_fontOk && m_screen == Screen::Main) {
        sf::Text title(m_font, utf8(tr(i18n::Id::Title)), 64);
        title.setFillColor(colors().text);
        const auto bounds = title.getLocalBounds();
        title.setOrigin(bounds.position + bounds.size / 2.f);
        title.setPosition({m_window.getSize().x / 2.f, 100.f});
        m_window.draw(title);
    }

    if (m_screen == Screen::Connect && m_fontOk) {
        const char* labels[] = {tr(i18n::Id::Server), tr(i18n::Id::TcpPort), tr(i18n::Id::UdpPort), tr(i18n::Id::Name)};
        const std::string* values[] = {&m_settings.host, &m_settings.tcp, &m_settings.udp, &m_settings.name};
        for (int i = 0; i < kFieldCount; ++i) {
            const sf::FloatRect box = fieldBox(i);
            sf::Text caption(m_font, utf8(labels[i]), 18);
            caption.setFillColor(colors().muted);
            caption.setPosition({box.position.x, box.position.y - 24.f});
            m_window.draw(caption);

            sf::RectangleShape field(box.size);
            field.setPosition(box.position);
            field.setFillColor(colors().fieldBg);
            field.setOutlineThickness(2.f);
            field.setOutlineColor(i == m_field ? colors().fieldFocus : colors().fieldBorder);
            m_window.draw(field);

            std::string shown = *values[i];
            if (i == m_field)
                shown.push_back('|');
            sf::Text value(m_font, utf8(shown), 22);
            value.setFillColor(colors().text);
            value.setPosition(box.position + sf::Vector2f(12.f, 8.f));
            m_window.draw(value);
        }
    }

    if (m_screen == Screen::Records && m_fontOk) {
        sf::Text title(m_font, utf8(tr(i18n::Id::Records)), 40);
        title.setFillColor(colors().text);
        const auto bounds = title.getLocalBounds();
        title.setOrigin({bounds.position.x + bounds.size.x / 2.f, bounds.position.y});
        title.setPosition({m_window.getSize().x / 2.f, 90.f});
        m_window.draw(title);

        if (m_records.empty()) {
            sf::Text empty(m_font, utf8(tr(i18n::Id::RecordsEmpty)), 20);
            empty.setFillColor(colors().muted);
            const auto emptyBounds = empty.getLocalBounds();
            empty.setOrigin({emptyBounds.position.x + emptyBounds.size.x / 2.f, emptyBounds.position.y});
            empty.setPosition({m_window.getSize().x / 2.f, 180.f});
            m_window.draw(empty);
        }
        float y = 180.f;
        for (std::size_t i = 0; i < m_records.size(); ++i) {
            const std::string line = std::to_string(i + 1) + ". " + m_records[i].name + "  " +
                                     std::to_string(m_records[i].score);
            sf::Text row(m_font, utf8(line), 24);
            row.setFillColor(colors().text);
            const auto rowBounds = row.getLocalBounds();
            row.setOrigin({rowBounds.position.x + rowBounds.size.x / 2.f, rowBounds.position.y});
            row.setPosition({m_window.getSize().x / 2.f, y});
            m_window.draw(row);
            y += 36.f;
        }
    }

    if (m_screen == Screen::Settings && m_fontOk) {
        sf::Text title(m_font, utf8(tr(i18n::Id::Settings)), 40);
        title.setFillColor(colors().text);
        const auto bounds = title.getLocalBounds();
        title.setOrigin({bounds.position.x + bounds.size.x / 2.f, bounds.position.y});
        title.setPosition({m_window.getSize().x / 2.f, 120.f});
        m_window.draw(title);
    }

    const std::vector<Button> list = buttons();
    const sf::Vector2f mouse(sf::Mouse::getPosition(m_window));
    for (std::size_t i = 0; i < list.size(); ++i) {
        const bool selected = list[i].box.contains(mouse) || static_cast<int>(i) == m_menuIndex;
        paintButton(list[i], selected);
    }

    if (m_fontOk && !m_error.empty()) {
        sf::Text error(m_font, utf8(m_error), 20);
        const bool pending = m_error == tr(i18n::Id::Connecting) || m_error == tr(i18n::Id::Loading);
        error.setFillColor(pending ? colors().muted : colors().danger);
        const auto bounds = error.getLocalBounds();
        error.setOrigin({bounds.position.x + bounds.size.x / 2.f, bounds.position.y});
        error.setPosition({m_window.getSize().x / 2.f, m_window.getSize().y - 78.f});
        m_window.draw(error);
    }

    if (m_fontOk) {
        const char* hint = tr(i18n::Id::HintMenu);
        if (m_screen == Screen::Connect)
            hint = tr(i18n::Id::HintConnect);
        else if (m_screen == Screen::Game)
            hint = tr(i18n::Id::HintGame);
        sf::Text line(m_font, utf8(hint), 16);
        line.setFillColor(colors().muted);
        const auto bounds = line.getLocalBounds();
        line.setOrigin({bounds.position.x + bounds.size.x / 2.f, bounds.position.y});
        line.setPosition({m_window.getSize().x / 2.f, m_window.getSize().y - 36.f});
        m_window.draw(line);
    }

    m_window.display();
}
