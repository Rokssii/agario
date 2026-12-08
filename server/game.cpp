#include "game.h"

#include <algorithm>
#include <cmath>
#include <random>

namespace {

// Стартовая клетка. Радиус 20 даёт очки 400 (20*20) и скорость ровно kBaseSpeed.
constexpr float kStartRadius = 20.f;
// Единиц мира в секунду у клетки стартового радиуса. Мир — квадрат 3000.
// Такая клетка пересекает его примерно за 3000/160 ≈ 19 секунд.
constexpr float kBaseSpeed = 160.f;
// Съесть можно только клетку заметно меньше своей.
// Условие: радиус охотника > радиус жертвы * 1.1.
// Равные круги друг друга не едят, иначе на одном тике оба исчезли бы.
constexpr float kEatRatio = 1.1f;
// Сколько точек еды сервер старается держать на карте. Съеденные
// докладываются в конце тика, а не по одной в момент поедания.
constexpr std::size_t kFoodTarget = 150;
// Мельче этого радиуса делиться нельзя: осколки стали бы меньше стартовой клетки.
// 36/sqrt(2) ≈ 25.5, то есть каждый осколок всё ещё крупнее новичка.
constexpr float kSplitMinRadius = 36.f;
// Начальная скорость броска осколка, единиц мира в секунду, вдоль взгляда игрока.
constexpr float kSplitBoost = 320.f;
// Сколько секунд свои осколки не слипаются. 8 секунд — это 160 тиков по 50 мс.
constexpr float kMergeCooldown = 8.f;
// Потолок числа своих кругов. Дальнейший пробел ничего не делает.
constexpr std::size_t kMaxCells = 8;

std::mt19937& rng()
{
    // Один генератор на процесс. tick вызывается из единственного потока asio,
    // поэтому отдельный мьютекс здесь не нужен.
    static std::mt19937 generator{std::random_device{}()};
    return generator;
}

}  // namespace

uint32_t Game::scoreOf(const Player& player)
{
    uint32_t score = 0;
    for (const Cell& cell : player.cells)
        score += static_cast<uint32_t>(cell.radius * cell.radius);
    return score;
}

uint32_t Game::join(std::string name, uint32_t forcedId)
{
    // Пустое имя в протоколе возможно: длина 0 законна. На карте такой игрок
    // был бы невидимой подписью, поэтому подставляем Player.
    if (name.empty())
        name = "Player";
    if (name.size() > protocol::MAX_NAME_LEN)
        name.resize(protocol::MAX_NAME_LEN);

    Player player;
    // 0 оставлен как «номер ещё не выдан». Жетон UDP тоже никогда не равен нулю.
    // forcedId — это возрождение: TCP-сессия уже знает id и просит тот же номер,
    // чтобы клиент не принял свои новые клетки за чужие. Если просто взять
    // nextPlayerId_, старый id остался бы в клиенте, а сервер выдал бы новый.
    // Когда возрождение заняло номер впереди счётчика, счётчик перескакивает
    // через него, иначе следующий новичок получил бы чужой id.
    player.id = forcedId != 0 ? forcedId : nextPlayerId_++;
    if (player.id >= nextPlayerId_)
        nextPlayerId_ = player.id + 1;
    player.name = std::move(name);

    Cell cell;
    cell.x = randCoord();
    cell.y = randCoord();
    cell.radius = kStartRadius;
    player.cells.push_back(cell);
    player.massScore = scoreOf(player);

    const uint32_t id = player.id;
    players_.insert_or_assign(id, std::move(player));

    if (food_.size() < kFoodTarget)
        spawnFood(kFoodTarget - food_.size());
    return id;
}

void Game::leave(uint32_t id)
{
    players_.erase(id);
}

void Game::setTarget(uint32_t id, float x, float y)
{
    const auto it = players_.find(id);
    if (it == players_.end())
        return;

    const float length = std::sqrt(x * x + y * y);
    // Короткий вектор — команда стоять. Раньше такой пакет игнорировался,
    // и клетка вечно ехала в последнюю сторону.
    if (length < 0.01f) {
        it->second.dirX = 0.f;
        it->second.dirY = 0.f;
        return;
    }
    it->second.dirX = x / length;
    it->second.dirY = y / length;
}

void Game::split(uint32_t id)
{
    // Делится самая крупная клетка, не все сразу. Так пробел предсказуем:
    // игрок видит, какой круг распадётся. Мелочь ниже kSplitMinRadius
    // и восьмая клетка сверх kMaxCells команду игнорируют без ошибки в сеть.
    const auto it = players_.find(id);
    if (it == players_.end() || it->second.cells.size() >= kMaxCells)
        return;
    Player& player = it->second;

    const auto biggest = std::max_element(
        player.cells.begin(), player.cells.end(),
        [](const Cell& a, const Cell& b) { return a.radius < b.radius; });
    if (biggest->radius < kSplitMinRadius)
        return;

    // Площадь круга пропорциональна r^2. Делим её пополам: оба радиуса
    // становятся r/sqrt(2), сумма площадей не меняется.
    Cell piece = *biggest;
    piece.radius = biggest->radius / std::sqrt(2.f);
    biggest->radius = piece.radius;
    piece.vx = player.dirX * kSplitBoost;
    piece.vy = player.dirY * kSplitBoost;
    piece.mergeCd = kMergeCooldown;
    biggest->mergeCd = kMergeCooldown;
    player.cells.push_back(piece);
}

std::vector<DeathEvent> Game::tick(float dt)
{
    // Порядок шагов важен, и его нельзя переставлять «для красоты».
    // Сначала все успевают сдвинуться, потом слипнуться, потом съесть еду,
    // потом зафиксировать очки, и только после этого есть друг друга.
    // Если считать очки после боя, у съеденного уже нет клеток и рекорд станет 0.
    // Если есть игроков до еды, голодный не успеет подрасти на этом же тике.
    //
    // 1. Сдвиг.
    //    Скорость от мыши: kBaseSpeed * (kStartRadius / radius) единиц/с.
    //    При радиусе 20 множитель равен 1. При радиусе 40 клетка вдвое медленнее.
    //    К ней прибавляется импульс деления vx,vy. Затухание: каждый тик
    //    остаётся доля max(0, 1 - 3*dt). При dt = 0.05 это 0.85, то есть
    //    за секунду (20 тиков) от броска остаётся 0.85^20 ≈ 4%.
    //    Координата зажимается так, чтобы круг целиком оставался внутри карты:
    //    центр не подходит к краю ближе, чем на свой радиус.
    for (auto& [id, player] : players_) {
        (void)id;
        for (Cell& cell : player.cells) {
            const float speed = kBaseSpeed * (kStartRadius / cell.radius);
            cell.x += player.dirX * speed * dt + cell.vx * dt;
            cell.y += player.dirY * speed * dt + cell.vy * dt;
            cell.vx *= std::max(0.f, 1.f - 3.f * dt);
            cell.vy *= std::max(0.f, 1.f - 3.f * dt);
            cell.x = std::clamp(cell.x, cell.radius, protocol::WORLD_SIZE - cell.radius);
            cell.y = std::clamp(cell.y, cell.radius, protocol::WORLD_SIZE - cell.radius);
            if (cell.mergeCd > 0.f)
                cell.mergeCd -= dt;
        }
    }

    // 2. Слияние своих клеток.
    //    Пара сливается, когда у обеих mergeCd уже 0 и расстояние между
    //    центрами меньше большего радиуса (круги сильно перекрылись).
    //    Новый радиус — из суммы площадей, как при поедании.
    //    Индекс j не увеличивается, если элемент стёрт: на его место
    //    встал следующий, и его надо проверить в этой же итерации.
    for (auto& [id, player] : players_) {
        (void)id;
        for (std::size_t i = 0; i + 1 < player.cells.size(); ++i) {
            for (std::size_t j = i + 1; j < player.cells.size();) {
                Cell& a = player.cells[i];
                Cell& b = player.cells[j];
                const float distance = std::hypot(a.x - b.x, a.y - b.y);
                if (a.mergeCd <= 0.f && b.mergeCd <= 0.f &&
                    distance < std::max(a.radius, b.radius)) {
                    a.radius = std::sqrt(a.radius * a.radius + b.radius * b.radius);
                    a.mergeCd = 0.f;
                    player.cells.erase(player.cells.begin() + static_cast<std::ptrdiff_t>(j));
                } else {
                    ++j;
                }
            }
        }
    }

    // 3. Еда.
    //    Точка съедена, если расстояние от центра клетки до точки меньше радиуса
    //    клетки: центр еды оказался внутри круга. Радиус еды в столкновении
    //    не участвует, он участвует только в прибавке площади (FOOD_RADIUS^2).
    //    Итератор piece, а не имя food: внешний контейнер тоже называется food_,
    //    и тень имени здесь уже однажды ломала цикл.
    for (auto& [id, player] : players_) {
        (void)id;
        for (Cell& cell : player.cells) {
            for (auto piece = food_.begin(); piece != food_.end();) {
                const float distance = std::hypot(cell.x - piece->x, cell.y - piece->y);
                if (distance < cell.radius) {
                    const float foodRadius = protocol::FOOD_RADIUS;
                    cell.radius = std::sqrt(cell.radius * cell.radius + foodRadius * foodRadius);
                    piece = food_.erase(piece);
                } else {
                    ++piece;
                }
            }
        }
    }

    // Очки фиксируются до поедания игроков. Иначе к моменту смерти клетки
    // уже стёрты и в таблицу попал бы ноль.
    for (auto& [id, player] : players_) {
        (void)id;
        player.massScore = scoreOf(player);
    }

    // 4. Кто кого.
    //    Большая клетка съедает меньшую, если центр жертвы внутри неё
    //    и радиус больше в kEatRatio раз. Съеденная клетка отдаёт свою площадь.
    //    Игрока из карты пока не удаляем: внешний цикл всё ещё идёт по players_,
    //    а erase испортил бы итераторы. Сначала собираем DeathEvent, потом стираем.
    //    any_of нужен, потому что у жертвы несколько клеток и её могут доесть
    //    в этом же двойном цикле ещё раз: в список смертей id попадает один раз.
    std::vector<DeathEvent> deaths;
    for (auto attacker = players_.begin(); attacker != players_.end(); ++attacker) {
        for (auto victim = players_.begin(); victim != players_.end(); ++victim) {
            if (attacker == victim)
                continue;
            Player& hunter = attacker->second;
            Player& prey = victim->second;
            for (std::size_t index = 0; index < prey.cells.size();) {
                bool eaten = false;
                for (Cell& hunterCell : hunter.cells) {
                    Cell& preyCell = prey.cells[index];
                    if (hunterCell.radius <= preyCell.radius * kEatRatio)
                        continue;
                    const float distance = std::hypot(hunterCell.x - preyCell.x, hunterCell.y - preyCell.y);
                    if (distance < hunterCell.radius) {
                        hunterCell.radius = std::sqrt(hunterCell.radius * hunterCell.radius +
                                                      preyCell.radius * preyCell.radius);
                        eaten = true;
                        break;
                    }
                }
                if (eaten)
                    prey.cells.erase(prey.cells.begin() + static_cast<std::ptrdiff_t>(index));
                else
                    ++index;
            }
            if (!prey.cells.empty())
                continue;
            const bool already = std::any_of(deaths.begin(), deaths.end(),
                                            [&](const DeathEvent& event) { return event.id == prey.id; });
            if (!already)
                deaths.push_back(DeathEvent{prey.id, prey.name, prey.massScore});
        }
    }

    for (const DeathEvent& event : deaths)
        players_.erase(event.id);

    if (food_.size() < kFoodTarget)
        spawnFood(kFoodTarget - food_.size());
    return deaths;
}

protocol::StateMsg Game::snapshot() const
{
    // В снимок попадает клетка, а не игрок целиком. У разделённого игрока
    // несколько PlayerState с одним id. score каждой записи — r^2 только
    // этого круга. Клиент, рисуя топ, сам складывает записи с одинаковым id.
    // Если положить сюда сумму, топ удвоил бы её на каждой клетке.
    protocol::StateMsg message;
    for (const auto& [id, player] : players_) {
        (void)id;
        for (const Cell& cell : player.cells) {
            protocol::PlayerState state;
            state.id = player.id;
            state.x = cell.x;
            state.y = cell.y;
            state.radius = cell.radius;
            state.score = static_cast<uint32_t>(cell.radius * cell.radius);
            state.name = player.name;
            message.players.push_back(std::move(state));
        }
    }
    message.food = food_;
    return message;
}

void Game::spawnFood(std::size_t count)
{
    food_.reserve(food_.size() + count);
    for (std::size_t i = 0; i < count; ++i) {
        protocol::FoodState piece;
        piece.id = nextFoodId_++;
        piece.x = randCoord();
        piece.y = randCoord();
        food_.push_back(piece);
    }
}

float Game::randCoord() const
{
    std::uniform_real_distribution<float> distribution(0.f, protocol::WORLD_SIZE);
    return distribution(rng());
}
