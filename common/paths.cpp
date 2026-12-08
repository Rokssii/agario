#include "paths.h"

// Реализация разная у Windows и Linux: у каждой ОС свой способ узнать
// путь запущенного файла. Если способ недоступен, остаётся текущий каталог.

#if defined(_WIN32)
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#include <windows.h>
#elif defined(__linux__)
#include <unistd.h>
#include <climits>
#endif

std::filesystem::path executableDirectory()
{
#if defined(_WIN32)
    // GetModuleFileNameA(nullptr) — полный путь текущего exe, не текущего каталога.
    // nullptr значит «этот процесс». A-версия пишет байты в системной ANSI-кодировке.
    // Для учебного пути из латинских букв этого хватает. Если буфер короче пути,
    // функция возвращает длину >= MAX_PATH и не ставит завершающий ноль так,
    // чтобы строке можно было доверять: тогда откатываемся к current_path.
    // MAX_PATH — ограничение классического WinAPI. Для учебного образца его
    // достаточно: сборка не кладётся в сверхдлинные пути.
    char buffer[MAX_PATH]{};
    const DWORD length = GetModuleFileNameA(nullptr, buffer, MAX_PATH);
    if (length == 0 || length >= MAX_PATH)
        return std::filesystem::current_path();
    return std::filesystem::path(buffer).parent_path();
#elif defined(__linux__)
    // /proc/self/exe — символическая ссылка на файл этого процесса.
    // readlink не дописывает '\0', поэтому буфер на байт короче PATH_MAX
    // и ноль ставится вручную. Отрицательная длина значит, что procfs недоступен.
    char buffer[PATH_MAX]{};
    const ssize_t length = ::readlink("/proc/self/exe", buffer, sizeof(buffer) - 1);
    if (length <= 0)
        return std::filesystem::current_path();
    buffer[length] = '\0';
    return std::filesystem::path(buffer).parent_path();
#else
    return std::filesystem::current_path();
#endif
}
