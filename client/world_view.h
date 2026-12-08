#pragma once

// Отрисовка мира и живого топа текущей партии.
//
// Снимки приходят пачками ~20 раз в секунду. Если рисовать сразу последний,
// клетка стоит 50 мс и прыгает. Класс хранит два последних снимка и рисует
// момент «сейчас минус один интервал». К этому времени оба соседних снимка
// уже получены, и между ними положение можно провести прямой.
//
// Пример. Снимки пришли в моменты 0.00 и 0.05. Интервал = 0.05.
// В момент 0.08 рисуем состояние на 0.03, то есть alpha = (0.03-0.00)/0.05 = 0.6:
// 60% пути от старой точки к новой. Пока второй снимок не пришёл, рисуется
// первый как есть: интерполировать ещё не с чем.
//
// Клетки одного игрока в снимке не пронумерованы отдельно, у них общий id.
// blend ищет пару жадно: новая клетка забирает ближайшую ещё не занятую
// клетку того же id из прошлого снимка. Только что отделившийся осколок
// пары не находит и появляется сразу в новой точке, без полёта из нуля.
// Еда сопоставляется по своему id: точки не двигаются сами, но сглаживание
// всё равно убирает дрожание, если пакет пришёл с другой задержкой.
//
// Камера смотрит в центр масс своих клеток. Вес клетки — её площадь r^2,
// не радиус: крупный кусок перетягивает взгляд сильнее мелкого.
// Если своих клеток нет (смерть), последняя точка камеры сохраняется,
// иначе экран прыгнул бы в (0, 0) под надписью «вас съели».

#include <SFML/Graphics.hpp>

#include <cstdint>

#include "protocol.h"
#include "theme.h"

class WorldView {
public:
    WorldView();

    void pushSnapshot(const protocol::StateMsg& state);
    // myId — кого держать в центре. viewRatio — высота/ширина окна,
    // чтобы прямоугольник камеры совпал с пропорциями экрана.
    void update(uint32_t myId, float viewRatio);
    void draw(sf::RenderTarget& target, bool dead, const theme::Palette& palette,
              const sf::String& deathText) const;

private:
    static sf::Color colorFor(uint32_t id);
    protocol::StateMsg interpolated() const;

    sf::Font m_font;
    bool m_fontOk = false;
    sf::Clock m_clock;

    protocol::StateMsg m_previous;
    protocol::StateMsg m_latest;
    protocol::StateMsg m_render;
    sf::Time m_previousAt;
    sf::Time m_latestAt;
    bool m_hasPrevious = false;
    bool m_hasLatest = false;

    uint32_t m_myId = 0;
    sf::Vector2f m_myPos;
    float m_myRadius = 20.f;
    sf::View m_camera;
};
