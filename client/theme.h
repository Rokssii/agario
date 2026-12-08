#pragma once

// Две готовые палитры. Игровые цвета клеток от темы не зависят:
// их задаёт номер игрока в WorldView::colorFor, иначе в светлой теме
// все круги пришлось бы перекрашивать, и игроки путались бы между партиями.
//
// Поля Palette идут в том же порядке, в каком заполняется theme.cpp.
// Менять порядок здесь и забыть массив нельзя: компилятор не подпишет
// цвет по имени, он склеит значения по позиции.
//
//   windowBg      фон меню и поля вокруг карты
//   button        обычная кнопка
//   buttonHover   кнопка под курсором или выбранная стрелками
//   buttonPrimary главная кнопка экрана («Играть», «Подключиться»)
//   fieldBg       заливка поля ввода
//   fieldBorder   рамка неактивного поля
//   fieldFocus    рамка поля, в которое сейчас попадает клавиатура
//   text          основной текст
//   muted         подписи полей и подсказки
//   danger        ошибка сети и надпись смерти
//   worldBg       заливка квадрата мира
//   worldBorder   обводка границы мира
//   leaderText    чужая строка живого топа
//   leaderSelf    своя строка живого топа
//   selfOutline   обводка своей клетки, чтобы отличить её от чужой того же цвета

#include <SFML/Graphics/Color.hpp>

namespace theme {

enum class Id { Dark, Light };

struct Palette {
    sf::Color windowBg;
    sf::Color button;
    sf::Color buttonHover;
    sf::Color buttonPrimary;
    sf::Color fieldBg;
    sf::Color fieldBorder;
    sf::Color fieldFocus;
    sf::Color text;
    sf::Color muted;
    sf::Color danger;
    sf::Color worldBg;
    sf::Color worldBorder;
    sf::Color leaderText;
    sf::Color leaderSelf;
    sf::Color selfOutline;
};

const Palette& palette(Id id);
Id toggle(Id id);

}  // namespace theme
