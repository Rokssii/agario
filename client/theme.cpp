#include "theme.h"

namespace theme {

const Palette& palette(Id id)
{
    // Объекты static живут весь процесс. Ссылка на них безопасна:
    // вызывающий не должен копировать палитру на каждый кадр и не должен
    // её удалять. Тёмная палитра — исходный вид игры. Светлая меняет фон
    // и текст местами по смыслу, но опасный цвет остаётся красным в обеих:
    // ошибка не должна становиться «спокойной» только из-за темы.
    // Порядок значений — порядок полей в theme.h.
    static const Palette dark{
        sf::Color(18, 20, 26),    sf::Color(36, 42, 54),    sf::Color(52, 60, 76),
        sf::Color(36, 122, 82),   sf::Color(32, 36, 46),    sf::Color(70, 78, 92),
        sf::Color(241, 196, 15),  sf::Color(236, 236, 236), sf::Color(150, 156, 168),
        sf::Color(255, 90, 90),   sf::Color(26, 30, 38),    sf::Color(90, 100, 120),
        sf::Color(220, 220, 220), sf::Color(255, 214, 10),  sf::Color::White,
    };
    static const Palette light{
        sf::Color(236, 239, 244), sf::Color(255, 255, 255), sf::Color(226, 232, 240),
        sf::Color(32, 128, 96),   sf::Color(255, 255, 255), sf::Color(180, 188, 200),
        sf::Color(180, 120, 0),   sf::Color(28, 32, 40),    sf::Color(90, 98, 112),
        sf::Color(176, 32, 32),   sf::Color(214, 220, 230), sf::Color(120, 130, 150),
        sf::Color(40, 44, 52),    sf::Color(140, 90, 0),    sf::Color(20, 20, 20),
    };
    return id == Id::Light ? light : dark;
}

Id toggle(Id id)
{
    return id == Id::Dark ? Id::Light : Id::Dark;
}

}  // namespace theme
