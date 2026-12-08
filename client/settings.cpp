#include "settings.h"

#include "paths.h"

#include <fstream>

std::filesystem::path settingsFilePath()
{
    return executableDirectory() / "agar_settings.txt";
}

Settings Settings::load(const std::filesystem::path& file)
{
    // Нет файла — не ошибка. Первый запуск ещё ничего не сохранял,
    // и меню должно открыться на значениях по умолчанию из структуры.
    Settings settings;
    std::ifstream input(file);
    if (!input)
        return settings;

    std::string line;
    while (std::getline(input, line)) {
        const auto split = line.find('=');
        if (split == std::string::npos)
            continue;
        const std::string key = line.substr(0, split);
        const std::string value = line.substr(split + 1);
        if (key == "lang")
            settings.lang = value == "en" ? i18n::Lang::En : i18n::Lang::Ru;
        else if (key == "theme")
            settings.theme = value == "light" ? theme::Id::Light : theme::Id::Dark;
        else if (key == "host" && !value.empty())
            settings.host = value;
        else if (key == "tcp" && !value.empty())
            settings.tcp = value;
        else if (key == "udp" && !value.empty())
            settings.udp = value;
        else if (key == "name" && !value.empty())
            settings.name = value;
    }
    return settings;
}

void Settings::save(const std::filesystem::path& file) const
{
    std::ofstream output(file, std::ios::trunc);
    if (!output)
        return;
    output << "lang=" << (lang == i18n::Lang::En ? "en" : "ru") << '\n';
    output << "theme=" << (theme == theme::Id::Light ? "light" : "dark") << '\n';
    output << "host=" << host << '\n';
    output << "tcp=" << tcp << '\n';
    output << "udp=" << udp << '\n';
    output << "name=" << name << '\n';
}
