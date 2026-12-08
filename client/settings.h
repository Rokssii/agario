#pragma once

// Настройки, которые должны пережить перезапуск клиента:
// язык, тема и последние введённые адрес, порты и имя.
//
// Файл текстовый, одна пара на строку, без кавычек и без пробелов вокруг '=':
//
//   lang=ru
//   theme=dark
//   host=127.0.0.1
//   tcp=9002
//   udp=9003
//   name=Player
//
// Незнакомая строка пропускается. Пустое значение не затирает поле структуры,
// поэтому битая строка host= оставляет адрес по умолчанию, а не пустую строку.
// Неизвестный язык читается как русский, неизвестная тема — как тёмная.
// Порты здесь остаются текстом: проверка «это число 1..65535» живёт в App,
// рядом с сообщением об ошибке на выбранном языке. Файл лежит рядом с exe,
// путь собирает settingsFilePath().

#include "i18n.h"
#include "theme.h"

#include <filesystem>
#include <string>

struct Settings {
    i18n::Lang lang = i18n::Lang::Ru;
    theme::Id theme = theme::Id::Dark;
    std::string host = "127.0.0.1";
    std::string tcp = "9002";
    std::string udp = "9003";
    std::string name = "Player";

    static Settings load(const std::filesystem::path& file);
    void save(const std::filesystem::path& file) const;
};

std::filesystem::path settingsFilePath();
