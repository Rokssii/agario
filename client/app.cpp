#include "app.h"

#include <cmath>
#include <iostream>
#include <optional>

App::App(const std::string& host, unsigned short tcpPort, unsigned short udpPort,
         const std::string& name)
    : m_client(host, tcpPort, udpPort), m_name(name)
{
    m_window.create(sf::VideoMode({1200, 675}), "Agario");
    m_window.setVerticalSyncEnabled(true);

    m_client.connect();
    m_client.sendJoin(name);
}

App::~App()
{
    if (m_client.isConnected())
    {
        try { m_client.send(protocol::make_leave()); }
        catch (...) {} // РїСЂРё РІС‹С…РѕРґРµ РѕС€РёР±РєРё СЃРµС‚Рё РЅРµ РєСЂРёС‚РёС‡РЅС‹
    }
}

void App::run()
{
    while (m_window.isOpen() && m_client.isConnected())
    {
        while (const std::optional event = m_window.pollEvent())
        {
            if (event->is<sf::Event::Closed>())
                m_window.close();
            else if (const auto* key = event->getIf<sf::Event::KeyPressed>())
            {
                if (key->code == sf::Keyboard::Key::Escape)
                    m_window.close();
                else if (key->code == sf::Keyboard::Key::Space)
                {
                    if (m_died)
                    {
                        // СЂРµСЃРїР°РІРЅ: СЃРµСЂРІРµСЂ РїСЂРёС€Р»С‘С‚ РЅРѕРІС‹Р№ WELCOME
                        m_client.sendJoin(m_name);
                        m_udpRegistered = false;
                    }
                    else if (m_myId != 0)
                        m_client.sendSplit();
                }
            }
        }

        // TCP: welcome / died
        for (const auto& msg : m_client.receive())
            handleTcp(msg);

        // СЂРµРіРёСЃС‚СЂР°С†РёСЏ UDP-РєР°РЅР°Р»Р° РїРѕСЃР»Рµ welcome (Рё РїРѕСЃР»Рµ РєР°Р¶РґРѕРіРѕ СЂРµСЃРїР°РІРЅР°)
        if (m_myId != 0 && !m_udpRegistered)
        {
            m_client.sendUdpHello(m_myId);
            m_udpRegistered = true;
            std::cout << "UDP Р·Р°СЂРµРіРёСЃС‚СЂРёСЂРѕРІР°РЅ\n";
        }

        // UDP: СЃРЅР°РїС€РѕС‚С‹ СЃРѕСЃС‚РѕСЏРЅРёСЏ
        for (const auto& msg : m_client.receiveUdp())
            handleUdp(msg);

        // РёРЅРїСѓС‚ 20 СЂР°Р· РІ СЃРµРєСѓРЅРґСѓ
        if (m_inputTimer.getElapsedTime() >= sf::milliseconds(50))
        {
            m_inputTimer.restart();
            updateInput();
        }

        if (m_myId != 0)
            {
                m_died = true;
                for (const auto& p : m_state.players)
                    if (p.id == m_myId)
                    {
                        m_died = false;
                        break;
                    }
            }
            m_view.update(m_state, m_myId,
            float(m_window.getSize().y) / float(m_window.getSize().x));
        draw();
    }

    if (!m_client.isConnected())
        std::cerr << "РЎРѕРµРґРёРЅРµРЅРёРµ СЃ СЃРµСЂРІРµСЂРѕРј РїРѕС‚РµСЂСЏРЅРѕ\n";
}

void App::handleTcp(const Message& msg)
{
    switch (msg.type)
    {
        case protocol::MSG_WELCOME:
        {
            protocol::WelcomeMsg w;
            if (protocol::parse_welcome(msg.payload, w))
            {
                if (w.id != m_myId)
                    m_udpRegistered = false;
                m_myId = w.id;
                m_died = false;
                std::cout << "Welcome, РІР°С€ id: " << m_myId << '\n';
            }
            break;
        }
        case protocol::MSG_DIED:
            std::cout << "Р’Р°СЃ СЃСЉРµР»Рё!\n";
            m_died = true;
            m_udpRegistered = false; // СЃРµСЂРІРµСЂ Р·Р°Р±С‹Р» РЅР°С€ UDP-Р°РґСЂРµСЃ, РїРµСЂРµСЂРµРіРёСЃС‚СЂРёСЂСѓРµРјСЃСЏ
            break;
        default:
            break;
    }
}

void App::handleUdp(const Message& msg)
{
    if (msg.type != protocol::MSG_STATE)
        return;
    protocol::StateMsg s;
    if (protocol::parse_state(msg.payload, s))
        m_state = std::move(s);
}

void App::updateInput()
{
    if (m_myId == 0 || m_died)
        return;

    sf::Vector2i mp = sf::Mouse::getPosition(m_window);
    sf::Vector2f center(float(m_window.getSize().x) / 2.f,
                        float(m_window.getSize().y) / 2.f);
    sf::Vector2f d = sf::Vector2f(mp) - center;
    float len = std::sqrt(d.x * d.x + d.y * d.y);
    if (len < 5.f)
        return; // РєСѓСЂСЃРѕСЂ РІ С†РµРЅС‚СЂРµ РѕРєРЅР° вЂ” СЃС‚РѕРёРј

    // СЃРµСЂРІРµСЂ Р¶РґС‘С‚ РЅРѕСЂРјР°Р»РёР·РѕРІР°РЅРЅРѕРµ РЅР°РїСЂР°РІР»РµРЅРёРµ вЂ” РїРѕРµРґРµС‚ РІ СЃС‚РѕСЂРѕРЅСѓ РєСѓСЂСЃРѕСЂР°
    m_client.sendInput(d.x / len, d.y / len);
}

void App::draw()
{
    m_window.clear(sf::Color(18, 20, 26));
    m_view.draw(m_window, m_died);
    m_window.display();
}
