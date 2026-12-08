#include "i18n.h"

namespace i18n {
namespace {

struct Line {
    const char* ru;
    const char* en;
};

// Порядок обязан совпадать с enum Id сверху вниз: нулевая строка — Title,
// последняя — RecordsHint. static_assert ниже сравнивает размер массива
// с числом значений enum. Он ловит забытую строку, но не перестановку:
// переставленные фразы соберутся и просто покажут не тот текст.
constexpr Line kLines[] = {
    {"Agario", "Agario"},
    {"Играть", "Play"},
    {"Рекорды", "Records"},
    {"Настройки", "Settings"},
    {"Выход", "Quit"},
    {"Назад", "Back"},
    {"Подключиться", "Connect"},
    {"Обновить", "Refresh"},
    {"Сервер", "Server"},
    {"TCP-порт", "TCP port"},
    {"UDP-порт", "UDP port"},
    {"Имя", "Name"},
    {"Подключение...", "Connecting..."},
    {"Загрузка...", "Loading..."},
    {"Сервер недоступен", "Server unreachable"},
    {"Не удалось разрешить адрес", "Could not resolve address"},
    {"Не удалось отправить данные", "Could not send data"},
    {"Сервер не ответил", "Server did not respond"},
    {"Порт должен быть числом от 1 до 65535", "Port must be a number from 1 to 65535"},
    {"Укажите адрес сервера", "Enter a server address"},
    {"Соединение с сервером потеряно", "Connection to the server was lost"},
    {"Язык", "Language"},
    {"Тема", "Theme"},
    {"Тёмная", "Dark"},
    {"Светлая", "Light"},
    {"Вас съели. Пробел — возродиться", "You were eaten. Space to respawn"},
    {"Стрелки и Enter. Esc — выход", "Arrows and Enter. Esc quits"},
    {"Enter — подключиться, Tab — следующее поле, Esc — назад",
     "Enter connects, Tab next field, Esc goes back"},
    {"Мышь — направление, пробел — деление, Esc — в меню",
     "Mouse steers, Space splits, Esc opens the menu"},
    {"Пока нет результатов", "No scores yet"},
    {"Таблица хранится на сервере. Нажмите «Обновить».",
     "The table is stored on the server. Press Refresh."},
};

}  // namespace

const char* text(Lang lang, Id id)
{
    const auto index = static_cast<unsigned>(id);
    static_assert(sizeof(kLines) / sizeof(kLines[0]) == static_cast<unsigned>(Id::RecordsHint) + 1,
                  "в таблицу строк не добавили новый Id");
    if (index >= sizeof(kLines) / sizeof(kLines[0]))
        return "";
    return lang == Lang::Ru ? kLines[index].ru : kLines[index].en;
}

Lang toggle(Lang lang)
{
    return lang == Lang::Ru ? Lang::En : Lang::Ru;
}

}  // namespace i18n
