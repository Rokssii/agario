// Точка входа клиента.
//
// Аргументы необязательны и перекрывают сохранённые настройки:
//   agar_client [хост] [tcp] [udp] [имя]
// Без аргументов берутся agar_settings.txt рядом с exe, а если файла нет —
// 127.0.0.1, порты 9002/9003 и имя Player.

#include "app.h"
#include "journal.h"
#include "paths.h"
#include "settings.h"

#include <iostream>
#include <string>

#ifdef _WIN32
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#include <windows.h>
#endif

namespace {

// Окно командной строки клиент не открывает. Текст ошибки всё равно попадает
// в agar_client.log. MessageBox нужен, если окно SFML ещё не создалось
// и прочитать журнал человек прямо сейчас не может.
void reportStartupError(const char* text)
{
#ifdef _WIN32
    MessageBoxA(nullptr, text, "Agario", MB_OK | MB_ICONERROR);
#else
    std::cerr << "Error: " << text << '\n';
#endif
}

}  // namespace

int main(int argc, char** argv)
{
    // Журнал открываем до любых действий, которые могут бросить исключение.
    // Иначе сообщение об ошибке запуска некуда будет записать.
    journal::open(executableDirectory() / "agar_client.log");
    journal::write("Client started");

    try {
        Settings settings = Settings::load(settingsFilePath());
        if (argc > 1)
            settings.host = argv[1];
        if (argc > 2)
            settings.tcp = argv[2];
        if (argc > 3)
            settings.udp = argv[3];
        if (argc > 4)
            settings.name = argv[4];

        App app(std::move(settings));
        app.run();
    } catch (const std::exception& error) {
        journal::write(std::string("Error: ") + error.what());
        reportStartupError(error.what());
        return 1;
    }
    return 0;
}
