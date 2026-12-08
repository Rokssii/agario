#include "records.h"

#include <algorithm>
#include <fstream>
#include <sstream>

Records::Records(std::filesystem::path file)
    : file_(std::move(file))
{
    load();
}

void Records::submit(const std::string& name, uint32_t score)
{
    // Нулевой результат не о чем рассказывать в таблице.
    if (score == 0)
        return;

    protocol::RecordEntry row;
    row.name = name.substr(0, protocol::MAX_NAME_LEN);
    if (row.name.empty())
        row.name = "Player";
    row.score = score;
    rows_.push_back(std::move(row));

    std::sort(rows_.begin(), rows_.end(),
              [](const protocol::RecordEntry& a, const protocol::RecordEntry& b) {
                  return a.score > b.score;
              });
    if (rows_.size() > kLimit)
        rows_.resize(kLimit);
    save();
}

std::vector<protocol::RecordEntry> Records::top() const
{
    return rows_;
}

void Records::load()
{
    // Нет файла — таблица пустая, это нормальный первый запуск.
    // Битая строка без имени пропускается, процесс из-за неё не падает:
    // файл мог поправить человек. После чтения снова сортируем и режем до 10,
    // потому что файл могли дописать руками не по убыванию.
    std::ifstream input(file_);
    if (!input)
        return;

    rows_.clear();
    std::string line;
    while (std::getline(input, line)) {
        if (line.empty())
            continue;
        // Формат строки: "<очки> <имя>". Имя идёт вторым, поэтому в нём
        // могут быть пробелы: читаем число, остаток строки — имя.
        std::istringstream stream(line);
        uint32_t score = 0;
        stream >> score;
        std::string name;
        std::getline(stream, name);
        if (!name.empty() && name.front() == ' ')
            name.erase(name.begin());
        if (name.empty())
            continue;
        rows_.push_back({name.substr(0, protocol::MAX_NAME_LEN), score});
    }
    std::sort(rows_.begin(), rows_.end(),
              [](const protocol::RecordEntry& a, const protocol::RecordEntry& b) {
                  return a.score > b.score;
              });
    if (rows_.size() > kLimit)
        rows_.resize(kLimit);
}

void Records::save() const
{
    std::ofstream output(file_, std::ios::trunc);
    if (!output)
        return;
    for (const protocol::RecordEntry& row : rows_)
        output << row.score << ' ' << row.name << '\n';
}
