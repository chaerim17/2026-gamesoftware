#include "stdafx.h"
#include "LevelOne.h"
#include <algorithm>
#include <chrono>
#include <cmath>
#include <cctype>

namespace
{
    uint32_t FreshSeed()
    {
        static uint32_t sequence = 0;
        return static_cast<uint32_t>(std::chrono::high_resolution_clock::now().time_since_epoch().count()) ^
               (++sequence * 2654435761u);
    }
}

LevelOne::LevelOne()
{
    // TODO: 게임 완성 단계에서 성장 정보 불러오기 복구.
    // progress.Load();
    NewMap();
    Notice("고향은 폐허가 되었습니다. 피난 흔적을 따라 북쪽의 사람들과 마을을 찾아가세요.");
}

LevelOne::~LevelOne()
{
    // TODO: 게임 완성 단계에서 종료 시 성장 정보 저장 복구.
    // progress.Save();
}

bool LevelOne::WantsQuit() const
{
    return quit;
}

void LevelOne::Save()
{
    // TODO: 게임 완성 단계에서 성장 정보 저장 복구.
    // saveFailed = !progress.Save();
    saveFailed = false;
}

void LevelOne::Notice(const std::string& text)
{
    notice = text;
    noticeTimer = 5;
}

void LevelOne::ShowPopup(Point p, const std::string& text, Color color)
{
    if (popups.size() >= 24)
    {
        popups.erase(popups.begin());
    }

    popups.push_back({p, text, color, 1.3f});
}

float LevelOne::Distance(Point a, Point b)
{
    float x = a.x - b.x;
    float y = a.y - b.y;
    return std::sqrt(x * x + y * y);
}

Point LevelOne::Normalize(Point value)
{
    float length = Distance(value, {0, 0});
    return length > .001f ? Point{value.x / length, value.y / length} : Point{.7071f, .7071f};
}

Point LevelOne::Project(Point p, float height) const
{
    float x = p.x - camera.x;
    float y = p.y - camera.y;
    return {640 + (x - y) * 28, 420 + (x + y) * 15 - height};
}

Point LevelOne::World(Point p) const
{
    float x = (p.x - 640) / 28;
    float y = (p.y - 420) / 15;
    return {camera.x + (x + y) * .5f, camera.y + (y - x) * .5f};
}

bool LevelOne::Visible(Point p, float margin) const
{
    Point screen = Project(p);
    return screen.x > -margin && screen.x < 1280 + margin && screen.y > -margin && screen.y < 800 + margin;
}

void LevelOne::NewMap()
{
    seed = FreshSeed();
    random.seed(seed);
    map.Generate(seed);
    player = map.Villages()[1].center;
    player.y += 2;
    camera = player;
    health = progress.MaxHealth();
    attackAge = 1;
    attackCooldown = immunity = pathTimer = 0;
    hitPending = false;
    enemies.clear();
    loot.clear();
    popups.clear();
    panel = Panel::None;
    ClearInput();
    flowTarget = map.Index(player);
    flow = map.Distances(flowTarget);

    monsterSpawns.clear();
    const int journey[] = {1, 0, 2, 3, 4};
    for (int link = 0; link < 4; ++link)
    {
        Point from = map.Villages()[journey[link]].center, to = map.Villages()[journey[link + 1]].center;
        Point direction = Normalize({to.x - from.x, to.y - from.y});
        float distance = Distance(from, to);
        for (int along = 11; along < static_cast<int>(distance) - 10; ++along)
            for (int side : {-12, -9, -6, -3, 3, 6, 9, 12})
            {
                Point point = {from.x + direction.x * along - direction.y * side,
                    from.y + direction.y * along + direction.x * side};
                if (map.VillageAt(point) < 0 && map.CanOccupy(point))
                    monsterSpawns.push_back(point);
            }
    }
    std::shuffle(monsterSpawns.begin(), monsterSpawns.end(), random);
    for (Point position : monsterSpawns)
    {
        bool occupied = false;
        for (const auto& enemy : enemies)
            if (Distance(position, enemy.position) < 2.5f)
                occupied = true;
        if (occupied)
            continue;
        Enemy enemy;
        enemy.home = enemy.position = position;
        enemy.kind = enemies.size() % 3 == 0 ? 1 : 0;
        enemy.health = enemy.kind ? 56 : 42;
        enemies.push_back(enemy);
        if (enemies.size() == 100)
            break;
    }
    rumorDeliveries.clear();
    moodEvents.clear();
    worldEvents.clear();
    nextWorldEvent = 1;
    PlaceNpcs();

    loot.push_back({{map.Camp().x + 2, map.Camp().y}, 0, 2});
    loot.push_back({{map.Camp().x - 2, map.Camp().y}, 1, 1});
    Notice("여러 거점이 흩어진 월드에 도착했습니다. 지도에서 마을을 찾아 이동하세요.");
}

void LevelOne::ClearInput()
{
    keys.fill(false);
    moving = false;
}

void LevelOne::KeyUp(unsigned char key)
{
    keys[static_cast<unsigned char>(std::tolower(key))] = false;
}

void LevelOne::KeyDown(unsigned char raw)
{
    unsigned char key = static_cast<unsigned char>(std::tolower(raw));

    if (keys[key])
    {
        return;
    }

    keys[key] = true;

    if (key == 27)
    {
        panel = panel == Panel::None ? Panel::Pause : Panel::None;
        ClearInput();
        Save();
        return;
    }

    if (key == 'p')
    {
        effects = !effects;
        return;
    }

    if (key == '\t')
    {
        showMap = !showMap;
        return;
    }

    if (panel == Panel::Pause || panel == Panel::Complete)
    {
        if (key == 'q')
        {
            Save();
            quit = true;
        }
        else if (key == 'n' && health > 0)
        {
            Save();
            NewMap();
        }

        return;
    }

    if (health <= 0)
    {
        if (key == 'r')
        {
            Respawn();
        }

        return;
    }

    if (key == 'c' || key == 'i' || key == 'h')
    {
        Panel target = key == 'c' ? Panel::Stats : key == 'i' ? Panel::Inventory : Panel::Help;
        panel = panel == target ? Panel::None : target;
        ClearInput();
        return;
    }

    if (panel == Panel::Stats && key >= '1' && key <= '3')
    {
        int maximum = progress.MaxHealth();

        if (progress.SpendPoint(key - '1'))
        {
            health += progress.MaxHealth() - maximum;
            Save();
            Notice("능력치가 상승했습니다.");
        }

        return;
    }

    if (panel == Panel::Inventory && key == 'f')
    {
        Heal();
        return;
    }

    if (panel != Panel::None)
    {
        return;
    }

    if (key == ' ')
    {
        StartAttack();
    }
    else if (key == 'e')
    {
        Interact();
    }
    else if (key == 'f')
    {
        Heal();
    }
}

void LevelOne::AttackAt(Point canvas)
{
    if (panel != Panel::None || health <= 0 || canvas.y < 180 || canvas.y > 742 ||
        (showMap && canvas.x >= 1040 && canvas.y <= 238))
    {
        return;
    }

    Point target = World(canvas);
    aim = Normalize({target.x - player.x, target.y - player.y});
    float dx = aim.x - aim.y;
    float dy = aim.x + aim.y;
    facing = std::fabs(dx) > std::fabs(dy) ? (dx < 0 ? 1 : 2) : (dy < 0 ? 3 : 0);
    StartAttack();
}

void LevelOne::StartAttack()
{
    if (health <= 0 || panel != Panel::None || attackCooldown > 0)
    {
        return;
    }

    attackAim = Normalize(aim);
    attackAge = 0;
    attackCooldown = .55f;
    hitPending = true;
}

void LevelOne::Defeat(Enemy& enemy)
{
    if (enemy.dead)
    {
        return;
    }

    enemy.dead = true;
    enemy.respawn = 2;
    int amount = enemy.kind ? 55 : 35;
    int previousMaximum = progress.MaxHealth();
    int gainedLevels = progress.AddExperience(amount);
    health += progress.MaxHealth() - previousMaximum;
    progress.kills = std::min(999999, progress.kills + 1);

    // Bound uncollected drops by stacking rewards of the same item type.
    int kind = random() % 3 == 0 ? 0 : 1;
    if (loot.size() < 100)
        loot.push_back({enemy.position, kind, 1});
    else
    {
        auto item = std::find_if(loot.begin(),
            loot.end(),
            [&](const Loot& entry)
            {
                return entry.kind == kind;
            });
        if (item != loot.end())
            item->quantity = std::min(999999, item->quantity + 1);
        else
            loot.push_back({enemy.position, kind, 1});
    }
    ShowPopup(enemy.position, "+" + std::to_string(amount) + " 경험치", {.95f, .75f, .32f});

    if (gainedLevels > 0)
    {
        Notice("레벨 " + std::to_string(progress.Level()) +
               " 달성! 기본 능력치 상승, C에서 성장 포인트를 배분하세요.");
    }

    Save();
}

void LevelOne::ResolveAttack()
{
    hitPending = false;

    for (Enemy& enemy : enemies)
    {
        float distance = Distance(player, enemy.position);

        if (enemy.dead || distance > 2.2f || !map.ClearLine(player, enemy.position))
        {
            continue;
        }

        Point direction = Normalize({enemy.position.x - player.x, enemy.position.y - player.y});

        if (distance > .4f && direction.x * attackAim.x + direction.y * attackAim.y < .38f)
        {
            continue;
        }

        int damage = std::max(1, progress.Attack() - (enemy.kind ? 2 : 1));
        enemy.health -= damage;
        enemy.flash = .18f;
        ShowPopup(enemy.position, std::to_string(damage), {1, .88f, .66f});

        if (enemy.health <= 0)
        {
            Defeat(enemy);
        }
    }
    for (size_t i = 0; i < npcs.size(); ++i)
    {
        const auto& npc = npcs[i];
        float distance = Distance(player, npc.position);
        if (npc.health <= 0 || distance > 2.2f || !map.ClearLine(player, npc.position))
            continue;
        Point direction = Normalize({npc.position.x - player.x, npc.position.y - player.y});
        if (distance > .4f && direction.x * attackAim.x + direction.y * attackAim.y < .38f)
            continue;
        HurtNpc(static_cast<int>(i), -1, progress.Attack());
    }
}

void LevelOne::UpdateEnemies(float dt)
{
    bool campSafe = Distance(player, map.Camp()) < 4;

    for (Enemy& enemy : enemies)
    {
        enemy.flash = std::max(0.f, enemy.flash - dt);
        enemy.cooldown = std::max(0.f, enemy.cooldown - dt);

        if (enemy.dead)
        {
            enemy.respawn -= dt;

            if (enemy.respawn <= 0)
            {
                if (!RespawnEnemy(enemy))
                    enemy.respawn = .5f;
            }

            continue;
        }

        float distance = Distance(player, enemy.position);

        if (campSafe || distance > (enemy.kind ? 10.f : 8.f))
        {
            continue;
        }

        if (distance <= 1.3f && map.ClearLine(enemy.position, player))
        {
            if (enemy.cooldown == 0)
            {
                enemy.cooldown = enemy.kind ? 1.f : 1.2f;

                if (immunity == 0)
                {
                    int damage = std::max(1, (enemy.kind ? 15 : 11) - progress.Defense());
                    health = std::max(0, health - damage);
                    immunity = .5f;
                    ShowPopup(player, "-" + std::to_string(damage), {1, .35f, .25f});

                    if (health == 0)
                    {
                        hitPending = false;
                        ClearInput();
                        Save();
                        return;
                    }
                }
            }
        }
        else
        {
            Point target = map.NextStep(enemy.position, player, flow);
            Point difference = {target.x - enemy.position.x, target.y - enemy.position.y};
            float remaining = Distance(target, enemy.position);
            Point direction = Normalize(difference);
            float amount = std::min(remaining, (enemy.kind ? 2.1f : 1.65f) * dt);
            Point old = enemy.position;
            Point next = {enemy.position.x + direction.x * amount, enemy.position.y};

            if (map.CanOccupy(next))
            {
                enemy.position = next;
            }

            next = {enemy.position.x, enemy.position.y + direction.y * amount};

            if (map.CanOccupy(next))
            {
                enemy.position = next;
            }

            enemy.gait += Distance(old, enemy.position) * 5;
            enemy.facing = direction.x - direction.y < 0 ? -1 : 1;
        }
    }
}

bool LevelOne::GoalReady() const
{
    return progress.Level() >= 3 && progress.strength + progress.vitality + progress.toughness >= 6 &&
           progress.collected > 0;
}

void LevelOne::Interact()
{
    bool collected = false;

    for (auto item = loot.begin(); item != loot.end();)
    {
        if (Distance(player, item->position) > 1.6f || !map.ClearLine(player, item->position))
        {
            ++item;
            continue;
        }

        int& inventory = item->kind == 0 ? progress.herbs : progress.hides;
        int limit = item->kind == 0 ? 999 : 999999;

        if (inventory >= limit)
        {
            ++item;
            continue;
        }

        int quantity = std::min(item->quantity, limit - inventory);
        inventory += quantity;
        item->quantity -= quantity;
        progress.collected = std::min(999999, progress.collected + quantity);
        Notice(std::string(item->kind == 0 ? "약초" : "가죽") + " " + std::to_string(quantity) + "개 획득");
        collected = true;

        if (item->quantity == 0)
        {
            item = loot.erase(item);
        }
        else
        {
            ++item;
        }
    }

    if (collected)
    {
        Save();
        return;
    }

    int nearNpc = NearestNpc();
    if (nearNpc >= 0)
    {
        auto& npc = npcs[nearNpc];
        auto relation = npc.relations.find(-1);
        if (relation != npc.relations.end() && relation->second < -10)
        {
            Notice(std::string(npc.name) + ": 당신을 믿지 않습니다.");
            return;
        }
        if (npc.service == 0)
        {
            if (progress.hides >= 2 && progress.herbs < 999 && npc.supplies > 0)
            {
                progress.hides -= 2;
                ++progress.herbs;
                --npc.supplies;
                Save();
                NpcEvent(
                    "trade", nearNpc, -1, npc.position, std::string(npc.name) + "이 플레이어와 물자 교환");
                Notice(std::string(npc.name) + ": 가죽 2개를 약초 1개로 교환했습니다.");
            }
            else
            {
                Notice(std::string(npc.name) +
                       ": 가죽 2개로 약초 1개를 교환합니다. 약초가 가득 차면 교환할 수 없습니다.");
            }
        }
        else if (npc.service == 1)
        {
            if (npc.supplies <= 0)
            {
                Notice(std::string(npc.name) + ": 치료할 약초가 없습니다.");
                return;
            }
            if (health >= progress.MaxHealth())
            {
                Notice(std::string(npc.name) + ": 이미 건강합니다.");
                return;
            }
            --npc.supplies;
            health = progress.MaxHealth();
            Save();
            NpcEvent("heal", nearNpc, -1, npc.position, std::string(npc.name) + "이 플레이어 치료");
            Notice(std::string(npc.name) + ": 상처를 치료했습니다.");
        }
        else if (npc.service == 4)
        {
            panel = Panel::Stats;
            ClearInput();
            Notice(std::string(npc.name) + ": 경험치로 얻은 성장 포인트를 배분하세요.");
        }
        else
        {
            Notice(std::string(npc.name) + ": " + npc.line + " / " + npc.action +
                   (npc.memory.empty() ? "" : " / " + npc.knowledgeSource + ": " + npc.memory));
        }
        return;
    }

    if (Distance(player, map.Camp()) < 2)
    {
        health = progress.MaxHealth();
        Save();

        if (GoalReady())
        {
            panel = Panel::Complete;
            ClearInput();
        }
        else
        {
            Notice("캠프에서 회복했습니다. 레벨 3과 성장 포인트 6개 배분을 마치고 돌아오세요.");
        }
    }
}

void LevelOne::Heal()
{
    if (progress.herbs <= 0 || health >= progress.MaxHealth())
    {
        Notice(progress.herbs <= 0 ? "약초가 없습니다. 전리품과 캠프 보급품을 확인하세요."
                                   : "이미 생명력이 가득합니다.");
        return;
    }

    --progress.herbs;
    int recovered = std::min(35, progress.MaxHealth() - health);
    health += recovered;
    ShowPopup(player, "+" + std::to_string(recovered) + " 회복", {.48f, .95f, .54f});
    Save();
}

void LevelOne::Respawn()
{
    player = map.Camp();
    player.y += 2;
    camera = player;
    health = progress.MaxHealth();
    immunity = 2;
    hitPending = false;
    attackCooldown = 0;
    attackAge = 1;
    pathTimer = 0;
    flowTarget = -1;
    panel = Panel::None;
    ClearInput();
    Notice("캠프로 돌아왔습니다. 경험치와 아이템은 유지됩니다.");
}

void LevelOne::Update(float dt)
{
    if (panel != Panel::None || health <= 0)
    {
        return;
    }

    dt = std::max(0.f, std::min(dt, .05f));
    clock += dt;
    noticeTimer = std::max(0.f, noticeTimer - dt);
    immunity = std::max(0.f, immunity - dt);
    attackCooldown = std::max(0.f, attackCooldown - dt);
    attackAge += dt;
    moving = false;

    float sx = (keys['d'] ? 1.f : 0.f) - (keys['a'] ? 1.f : 0.f);
    float sy = (keys['s'] ? 1.f : 0.f) - (keys['w'] ? 1.f : 0.f);

    if (sx != 0 || sy != 0)
    {
        Point direction = Normalize({sx / 28 + sy / 15, sy / 15 - sx / 28});
        aim = direction;
        facing = std::fabs(sx) > std::fabs(sy) ? (sx < 0 ? 1 : 2) : (sy < 0 ? 3 : 0);
        float speed = attackAge < .3f ? 5.4f : 6.f;
        Point old = player;
        Point delta = {direction.x * speed * dt, direction.y * speed * dt};
        Point next = {old.x + delta.x, old.y + delta.y};

        if (map.CanOccupy(next))
        {
            player = next;
        }
        else
        {
            // Slide along obstacles when the combined movement is blocked.
            Point horizontal = {old.x + delta.x, old.y};
            if (map.CanOccupy(horizontal))
            {
                player = horizontal;
            }

            Point vertical = {player.x, old.y + delta.y};
            if (map.CanOccupy(vertical))
            {
                player = vertical;
            }
        }

        moving = Distance(old, player) > .001f;
        steps += Distance(old, player) * 3.3f;
    }

    if (keys[' '] && attackCooldown == 0)
    {
        StartAttack();
    }

    if (hitPending && attackAge >= .12f)
    {
        ResolveAttack();
    }

    pathTimer -= dt;

    if (pathTimer <= 0)
    {
        int target = map.Index(player);
        if (target != flowTarget)
        {
            flow = map.Distances(target);
            flowTarget = target;
        }
        pathTimer = .2f;
    }

    UpdateEnemies(dt);
    UpdateNpcs(dt);
    float blend = 1 - std::exp(-dt * 6);
    camera.x += (player.x - camera.x) * blend;
    camera.y += (player.y - camera.y) * blend;

    for (Popup& popup : popups)
    {
        popup.life -= dt;
    }

    popups.erase(std::remove_if(popups.begin(),
                     popups.end(),
                     [](const Popup& popup)
                     {
                         return popup.life <= 0;
                     }),
        popups.end());
}

bool LevelOne::RespawnEnemy(Enemy& enemy)
{
    if (monsterSpawns.empty())
        return false;
    size_t start = random() % monsterSpawns.size();
    for (size_t i = 0; i < monsterSpawns.size(); ++i)
    {
        Point point = monsterSpawns[(start + i) % monsterSpawns.size()];
        if (Distance(point, enemy.position) < 12 || Distance(point, player) < 10)
            continue;
        bool occupied = false;
        for (const auto& other : enemies)
            if (!other.dead && Distance(point, other.position) < 2)
                occupied = true;
        for (const auto& npc : npcs)
            if (npc.health > 0 && Distance(point, npc.position) < 4)
                occupied = true;
        if (occupied)
            continue;
        enemy.home = enemy.position = point;
        enemy.health = enemy.kind ? 56 : 42;
        enemy.dead = false;
        enemy.cooldown = 1;
        enemy.respawn = 0;
        enemy.flash = 0;
        enemy.gait = 0;
        return true;
    }
    return false;
}
