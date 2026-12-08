#pragma once

// Тексты интерфейса.
//
// Два языка зашиты в код, без gettext и без внешних файлов: учебному клиенту
// важно видеть, какая строка откуда берётся. Новый язык — это ещё одна ветка
// в text() и ещё одно поле в таблице kLines. Идентификаторы не переводятся,
// переводится только возврат text().
//
// Порядок enum Id и порядок строк kLines — один и тот же. text() приводит Id
// к числу и берёт элемент массива. Если вставить значение в середину enum
// и забыть строку, static_assert в i18n.cpp остановит сборку. Пустая строка
// в конце text() — защита на случай, если assert выключен и индекс всё же чужой.
//
// Литералы в исходнике — UTF-8. Корневой CMakeLists добавляет MSVC флаг /utf-8,
// иначе компилятор прочитал бы кириллицу в системной кодировке и на экране
// были бы чужие байты. Файл настроек пишет не эти фразы, а короткие ключи
// "ru" / "en": перевод от языка файла не зависит.

namespace i18n {

enum class Lang { Ru, En };

enum class Id {
    Title,
    Play,
    Records,
    Settings,
    Quit,
    Back,
    Connect,
    Refresh,
    Server,
    TcpPort,
    UdpPort,
    Name,
    Connecting,
    Loading,
    ServerDown,
    ResolveFailed,
    SendFailed,
    Timeout,
    PortInvalid,
    HostEmpty,
    ConnectionLost,
    Language,
    Theme,
    ThemeDark,
    ThemeLight,
    Died,
    HintMenu,
    HintConnect,
    HintGame,
    RecordsEmpty,
    RecordsHint,
};

const char* text(Lang lang, Id id);
Lang toggle(Lang lang);

}  // namespace i18n
