#include "journal.h"

#include <ctime>
#include <fstream>

namespace {

std::ofstream g_file;

// Местное время, не UTC: по журналу сверяют момент на часах игрока.
std::string stamp()
{
    const std::time_t now = std::time(nullptr);
    std::tm local{};
#if defined(_WIN32)
    localtime_s(&local, &now);
#else
    localtime_r(&now, &local);
#endif
    char text[32]{};
    if (std::strftime(text, sizeof(text), "%Y-%m-%d %H:%M:%S", &local) == 0)
        return "0000-00-00 00:00:00";
    return text;
}

}  // namespace

namespace journal {

void open(const std::filesystem::path& file)
{
    if (g_file.is_open())
        g_file.close();
    // app, не trunc: старые запуски остаются в том же файле.
    // Каталог exe уже существует, отдельно создавать его не нужно.
    g_file.open(file, std::ios::app);
}

void write(const std::string& message)
{
    if (!g_file.is_open() || message.empty())
        return;
    // Сейчас журнал зовут из одного потока: кадр окна у клиента и io_context
    // у сервера. Отдельный мьютекс не нужен, пока запись не уедет в другой поток.
    g_file << stamp() << ' ' << message << '\n';
    g_file.flush();
}

}  // namespace journal
