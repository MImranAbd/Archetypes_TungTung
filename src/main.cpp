#include <raylib.h>
#include <cmath>
#include <ctime>
#include <memory>
#include <string>
#include <utility>
#include <vector>
#include "ball.h"
#include "enemies.h"
#include "battle.h"
#include "party.h"
#include "inventory.h"
#include "equipment.h"
#include "map.h"
#include "ui.h"
#include "audio.h"

namespace
{
    bool IsUiSelectionPressed()
    {
        return IsKeyPressed(KEY_UP) || IsKeyPressed(KEY_DOWN) ||
            IsKeyPressed(KEY_LEFT) || IsKeyPressed(KEY_RIGHT) ||
            IsKeyPressed(KEY_W) || IsKeyPressed(KEY_A) ||
            IsKeyPressed(KEY_S) || IsKeyPressed(KEY_D) ||
            IsKeyPressed(KEY_ENTER) || IsKeyPressed(KEY_SPACE) ||
            IsKeyPressed(KEY_J) || IsKeyPressed(KEY_K) ||
            IsKeyPressed(KEY_ESCAPE) ||
            IsMouseButtonPressed(MOUSE_BUTTON_LEFT);
    }
}

enum class AppState
{
    MainMenu,
    Playing
};

enum class BackgroundTrack
{
    None,
    Home,
    Dungeon,
    Battle
};

int main()
{
    constexpr int screenWidth = 1920;
    constexpr int screenHeight = 1080;

    SetRandomSeed(static_cast<unsigned int>(time(nullptr)));

    Ball ball;
    Party party;
    Inventory inventory;
    GameMap map;

    int spawnX = 0;
    int spawnY = 0;
    map.Generate(spawnX, spawnY);
    ball.SetGridPosition(spawnX, spawnY);

    std::vector<Enemy> enemies;
    int encounterEnemyIndex = -1;

    inventory.Add(ItemType::Herb, 1);
    inventory.Add(ItemType::Revive, 1);
    inventory.AddEquipment(EquipmentId::IronSword, 1);
    inventory.AddEquipment(EquipmentId::LeatherArmor, 1);

    std::unique_ptr<Battle> battle;

    InitWindow(screenWidth, screenHeight, "ARCHETYPES");
    SetExitKey(KEY_NULL);
    SetTargetFPS(60);

    UI ui;

    InitAudioDevice();

    Music homeMusic = {};
    Music dungeonMusic = {};
    Music battleMusic = {};

    if (IsAudioDeviceReady())
    {
        Audio::Load();
        homeMusic = LoadMusicStream("res/ost/Home Screen Background Sound.mp3");
        dungeonMusic = LoadMusicStream("res/ost/Dungeon Background Sound.mp3");
        battleMusic = LoadMusicStream("res/ost/BattleB2.mp3");
        homeMusic.looping = true;
        dungeonMusic.looping = true;
        battleMusic.looping = true;

        if (homeMusic.frameCount > 0)
            SetMusicVolume(homeMusic, 0.7f);
        else
            TraceLog(LOG_WARNING, "Audio: unable to load home screen music");

        if (dungeonMusic.frameCount > 0)
            SetMusicVolume(dungeonMusic, 0.7f);
        else
            TraceLog(LOG_WARNING, "Audio: unable to load dungeon music");

        if (battleMusic.frameCount > 0)
            SetMusicVolume(battleMusic, 0.7f);
        else
            TraceLog(LOG_WARNING, "Audio: unable to load battle music");
    }

    AppState state = AppState::MainMenu;
    BackgroundTrack activeBackgroundTrack = BackgroundTrack::None;
    int menuSelection = 0;
    bool helpOpen = false;
    bool quitRequested = false;
    bool ending = false;

    auto musicForTrack = [&](BackgroundTrack track) -> Music*
    {
        switch (track)
        {
            case BackgroundTrack::Home: return &homeMusic;
            case BackgroundTrack::Dungeon: return &dungeonMusic;
            case BackgroundTrack::Battle: return &battleMusic;
            case BackgroundTrack::None: return nullptr;
        }

        return nullptr;
    };

    auto switchBackgroundTrack = [&](BackgroundTrack track)
    {
        if (track == activeBackgroundTrack)
            return;

        Music* activeMusic = musicForTrack(activeBackgroundTrack);
        if (activeMusic != nullptr && activeMusic->frameCount > 0)
            StopMusicStream(*activeMusic);

        activeBackgroundTrack = BackgroundTrack::None;

        Music* nextMusic = musicForTrack(track);
        if (nextMusic == nullptr || nextMusic->frameCount <= 0 ||
            nextMusic->stream.buffer == nullptr)
            return;

        SeekMusicStream(*nextMusic, 0.0f);
        PlayMusicStream(*nextMusic);
        activeBackgroundTrack = track;
    };

    bool pendingBattle = false;
    bool pendingAmbush = false;
    float pendingBattleTimer = 0.0f;

    std::string itemNotice;
    float itemNoticeTimer = 0.0f;

    bool pauseOpen = false;
    PauseMenuState pauseMenu;

    int dungeonFloor = 1;

    Camera2D overworldCamera = {};
    overworldCamera.offset = { screenWidth / 2.0f, screenHeight / 2.0f };
    overworldCamera.zoom = 2.0f;
    bool snapCamera = true;

    auto updateOverworldCamera = [&](float deltaTime)
    {
        const float targetX = ball.GetPixelX();
        const float targetY = ball.GetPixelY();

        if (snapCamera)
        {
            overworldCamera.target = { targetX, targetY };
        }
        else
        {
            const float follow = 1.0f - std::exp(-8.0f * deltaTime);
            overworldCamera.target.x += (targetX - overworldCamera.target.x) * follow;
            overworldCamera.target.y += (targetY - overworldCamera.target.y) * follow;
        }

        const float halfWidth = screenWidth / (2.0f * overworldCamera.zoom);
        const float halfHeight = screenHeight / (2.0f * overworldCamera.zoom);
        const float worldWidth = GameMap::Cols * Ball::cellSize;
        const float worldHeight = GameMap::Rows * Ball::cellSize;

        if (worldWidth <= halfWidth * 2.0f)
            overworldCamera.target.x = worldWidth / 2.0f;
        else if (overworldCamera.target.x < halfWidth)
            overworldCamera.target.x = halfWidth;
        else if (overworldCamera.target.x > worldWidth - halfWidth)
            overworldCamera.target.x = worldWidth - halfWidth;

        if (worldHeight <= halfHeight * 2.0f)
            overworldCamera.target.y = worldHeight / 2.0f;
        else if (overworldCamera.target.y < halfHeight)
            overworldCamera.target.y = halfHeight;
        else if (overworldCamera.target.y > worldHeight - halfHeight)
            overworldCamera.target.y = worldHeight - halfHeight;
    };

    auto hasActiveEnemies = [&]()
    {
        for (const Enemy& enemy : enemies)
        {
            if (enemy.IsActive())
                return true;
        }

        return false;
    };

    auto loadDungeon = [&]()
    {
        int newSpawnX = 0;
        int newSpawnY = 0;
        const bool bossFloor = (dungeonFloor % 5 == 0);
        map.Generate(newSpawnX, newSpawnY, bossFloor);
        ball.SetGridPosition(newSpawnX, newSpawnY);
        map.Reveal(newSpawnX, newSpawnY, 7);
        snapCamera = true;

        enemies.clear();
        encounterEnemyIndex = -1;
        itemNotice.clear();
        itemNoticeTimer = 0.0f;

        if (bossFloor)
        {
            const EnemyKind bossKind = BossKindForFloor(dungeonFloor);

            enemies.emplace_back(24, 13, GetEnemyDef(bossKind).hp, bossKind);
        }
        else
        {
            const int enemyCount = GetRandomValue(2, 3);

            for (int i = 0; i < enemyCount; i++)
            {
                int newEnemyX = newSpawnX;
                int newEnemyY = newSpawnY;
                bool placed = false;

                for (int attempt = 0; attempt < 40; attempt++)
                {
                    if (!map.FindFreeCell(newEnemyX, newEnemyY,
                        newSpawnX, newSpawnY, 8))
                        break;

                    bool occupied = false;

                    for (const Enemy& other : enemies)
                    {
                        if (other.GetGridX() == newEnemyX &&
                            other.GetGridY() == newEnemyY)
                        {
                            occupied = true;
                            break;
                        }
                    }

                    if (!occupied)
                    {
                        placed = true;
                        break;
                    }
                }

                if (!placed)
                {
                    for (int cellY = 0; cellY < GameMap::Rows && !placed; cellY++)
                    {
                        for (int cellX = 0; cellX < GameMap::Cols && !placed; cellX++)
                        {
                            if (map.IsWall(cellX, cellY)) continue;
                            if (cellX == newSpawnX && cellY == newSpawnY) continue;
                            if (cellX == map.GetExitX() &&
                                cellY == map.GetExitY())
                                continue;

                            bool occupied = false;

                            for (const Enemy& other : enemies)
                            {
                                if (other.GetGridX() == cellX &&
                                    other.GetGridY() == cellY)
                                {
                                    occupied = true;
                                    break;
                                }
                            }

                            if (occupied) continue;

                            newEnemyX = cellX;
                            newEnemyY = cellY;
                            placed = true;
                        }
                    }
                }

                if (!placed)
                    continue;

                const EnemyKind kind =
                    RandomEnemyKindForFloor(dungeonFloor, false);

                enemies.emplace_back(newEnemyX, newEnemyY,
                    GetEnemyDef(kind).hp, kind);
            }
        }
    };

    auto tryDescend = [&]()
    {
        if (dungeonFloor % 5 == 0 && hasActiveEnemies())
            return;

        if (dungeonFloor >= 25)
        {
            ending = true;
            return;
        }

        dungeonFloor++;
        loadDungeon();
    };

    auto DescribeChestReward = [](const GameMap::ChestReward& reward)
    {
        std::string text = reward.isEquipment
            ? GetEquipment(reward.equipment).name
            : ItemName(reward.item);

        if (reward.quantity > 1)
            text += " x" + std::to_string(reward.quantity);

        return text;
    };

    auto startNewGame = [&]()
    {
        party = Party();
        inventory = Inventory();
        itemNotice.clear();
        itemNoticeTimer = 0.0f;
        inventory.Add(ItemType::Herb, 1);
        inventory.Add(ItemType::Revive, 1);
        inventory.AddEquipment(EquipmentId::IronSword, 1);
        inventory.AddEquipment(EquipmentId::LeatherArmor, 1);

        dungeonFloor = 1;
        battle.reset();

        pendingBattle = false;
        pendingAmbush = false;
        pauseOpen = false;
        pauseMenu = PauseMenuState();

        loadDungeon();
        state = AppState::Playing;
    };

    auto usePauseItem = [&](int targetIndex)
    {
        const ItemCategory category = static_cast<ItemCategory>(pauseMenu.itemCategory);
        std::vector<const ItemStack*> items = ItemStacksInCategory(inventory, category);

        if (items.empty())
        {
            pauseMenu.itemIndex = 0;
            pauseMenu.itemTargeting = false;
            return;
        }

        if (pauseMenu.itemIndex < 0 ||
            pauseMenu.itemIndex >= static_cast<int>(items.size()))
            pauseMenu.itemIndex = 0;

        const ItemType type = items[pauseMenu.itemIndex]->type;

        if (ItemCategoryOf(type) != ItemCategory::Healing)
        {
            pauseMenu.message = "That item cannot be used here.";
            return;
        }

        if (ItemRevives(type))
        {
            if (targetIndex < 0 ||
                targetIndex >= static_cast<int>(party.Members().size()))
                return;

            Character& target = party.Members()[targetIndex];

            if (target.hp > 0)
            {
                pauseMenu.message = std::string(target.name) + " is not fallen.";
                return;
            }

            int restored = ItemReviveHp(type);
            if (restored > target.maxHp) restored = target.maxHp;

            target.hp = restored;
            target.smirk = false;
            target.anxious = false;
            inventory.Consume(type);
            Audio::Play(Audio::Effect::Heal);

            pauseMenu.message = std::string(ItemName(type)) + " revives "
                + target.name + " with " + std::to_string(restored) + " HP!";
            pauseMenu.itemTargeting = false;

            std::vector<const ItemStack*> remaining =
                ItemStacksInCategory(inventory, category);

            if (remaining.empty())
                pauseMenu.itemIndex = 0;
            else if (pauseMenu.itemIndex >= static_cast<int>(remaining.size()))
                pauseMenu.itemIndex = static_cast<int>(remaining.size()) - 1;

            return;
        }

        if (targetIndex < 0 ||
            targetIndex >= static_cast<int>(party.Members().size()))
            return;

        Character& target = party.Members()[targetIndex];

        if (target.hp <= 0)
        {
            pauseMenu.message = "Cannot heal a fallen ally.";
            return;
        }

        if (target.hp >= target.maxHp)
        {
            pauseMenu.message = "HP is already full.";
            return;
        }

        int healed = ItemHeal(type);
        const int missing = target.maxHp - target.hp;
        if (healed > missing) healed = missing;

        target.hp += healed;
        inventory.Consume(type);
        Audio::Play(Audio::Effect::Heal);

        pauseMenu.message = std::string(ItemName(type)) + " restores "
            + std::to_string(healed) + " HP to " + target.name + ".";
        pauseMenu.itemTargeting = false;

        std::vector<const ItemStack*> remaining =
            ItemStacksInCategory(inventory, category);

        if (remaining.empty())
            pauseMenu.itemIndex = 0;
        else if (pauseMenu.itemIndex >= static_cast<int>(remaining.size()))
            pauseMenu.itemIndex = static_cast<int>(remaining.size()) - 1;
    };

    auto applyEquipment = [&]()
    {
        if (pauseMenu.memberIndex < 0 ||
            pauseMenu.memberIndex >= static_cast<int>(party.Members().size()))
            return;

        const EquipSlot slot = static_cast<EquipSlot>(pauseMenu.equipSlot);
        std::vector<EquipmentId> options = EquipmentOptions(
            party.Members()[pauseMenu.memberIndex], slot, inventory);

        if (options.empty())
            return;

        if (pauseMenu.equipChoice < 0 ||
            pauseMenu.equipChoice >= static_cast<int>(options.size()))
            pauseMenu.equipChoice = 0;

        const EquipmentId id = options[pauseMenu.equipChoice];

        if (party.EquipItem(pauseMenu.memberIndex, slot, id, inventory))
        {
            Audio::Play(Audio::Effect::Equip);
            pauseMenu.message = std::string(EquipSlotName(slot)) + ": "
                + GetEquipment(id).name;
        }
        else
        {
            pauseMenu.message = "Cannot equip that.";
        }

        pauseMenu.equipStep = 1;
    };

    auto centerEquipmentChoice = [&]()
    {
        const EquipSlot slot = static_cast<EquipSlot>(pauseMenu.equipSlot);
        const Character& member = party.Members()[pauseMenu.memberIndex];

        EquipmentId current = EquipmentId::None;
        if (slot == EquipSlot::Weapon) current = member.weapon;
        else if (slot == EquipSlot::Armor) current = member.armor;
        else current = member.accessory;

        std::vector<EquipmentId> options = EquipmentOptions(member, slot, inventory);

        pauseMenu.equipChoice = 0;

        for (int i = 0; i < static_cast<int>(options.size()); i++)
        {
            if (options[i] == current)
            {
                pauseMenu.equipChoice = i;
                break;
            }
        }
    };

    while (!quitRequested && !WindowShouldClose())
    {
        if (!battle && (state == AppState::MainMenu || pauseOpen || ending) &&
            IsUiSelectionPressed())
            Audio::Play(Audio::Effect::Select);

        ui.Update(GetFrameTime()); //tunng

        if (itemNoticeTimer > 0.0f)
        {
            itemNoticeTimer -= GetFrameTime();

            if (itemNoticeTimer < 0.0f)
                itemNoticeTimer = 0.0f;
        }

        const BackgroundTrack requestedTrack = state == AppState::MainMenu
            ? BackgroundTrack::Home
            : (battle ? BackgroundTrack::Battle : BackgroundTrack::Dungeon);
        switchBackgroundTrack(requestedTrack);

        Music* activeMusic = musicForTrack(activeBackgroundTrack);
        if (activeMusic != nullptr)
            UpdateMusicStream(*activeMusic);

        if (ending)
        {
            if (IsKeyPressed(KEY_ENTER) || IsKeyPressed(KEY_SPACE) ||
                IsKeyPressed(KEY_J) || IsKeyPressed(KEY_K) ||
                IsKeyPressed(KEY_ESCAPE))
            {
                ending = false;
                state = AppState::MainMenu;
            }

            BeginDrawing();
            ui.DrawEnding();
            EndDrawing();
            continue;
        }

        if (state == AppState::MainMenu) //tung
        {
            if (helpOpen)
            {
                if (IsKeyPressed(KEY_ENTER) || IsKeyPressed(KEY_SPACE) ||
                    IsKeyPressed(KEY_J) || IsKeyPressed(KEY_ESCAPE) ||
                    IsKeyPressed(KEY_K))
                {
                    helpOpen = false;
                }
            }
            else
            {
                if (IsKeyPressed(KEY_UP) || IsKeyPressed(KEY_W))
                    menuSelection = (menuSelection + 2) % 3;

                if (IsKeyPressed(KEY_DOWN) || IsKeyPressed(KEY_S))
                    menuSelection = (menuSelection + 1) % 3;

                if (IsKeyPressed(KEY_ENTER) || IsKeyPressed(KEY_SPACE) ||
                    IsKeyPressed(KEY_J))
                {
                    if (menuSelection == 0) startNewGame();
                    else if (menuSelection == 1) helpOpen = true;
                    else quitRequested = true;
                }
            }

            BeginDrawing();
            const int clicked = ui.DrawMainMenu(menuSelection, helpOpen);
            EndDrawing();

            if (!helpOpen && clicked >= 0)
            {
                if (clicked == 0) startNewGame();
                else if (clicked == 1) helpOpen = true;
                else quitRequested = true;
            }

            continue;
        }

        if (!battle)
        {
            if (pauseOpen)
            {
                if (pauseMenu.page == PausePage::Root)
                {
                    if (IsKeyPressed(KEY_UP) || IsKeyPressed(KEY_W))
                        pauseMenu.menuIndex = (pauseMenu.menuIndex + 5) % 6;

                    if (IsKeyPressed(KEY_DOWN) || IsKeyPressed(KEY_S))
                        pauseMenu.menuIndex = (pauseMenu.menuIndex + 1) % 6;

                    if (IsKeyPressed(KEY_ENTER) || IsKeyPressed(KEY_SPACE) ||
                        IsKeyPressed(KEY_J))
                    {
                        pauseMenu.page = static_cast<PausePage>(
                            static_cast<int>(PausePage::Items) + pauseMenu.menuIndex);
                        pauseMenu.message.clear();
                        pauseMenu.itemTargeting = false;
                        pauseMenu.equipStep = 0;
                    }

                    if (IsKeyPressed(KEY_K) || IsKeyPressed(KEY_ESCAPE) ||
                        IsKeyPressed(KEY_P) || IsKeyPressed(KEY_I) ||
                        IsKeyPressed(KEY_TAB))
                        pauseOpen = false;
                }
                else
                {
                    if (IsKeyPressed(KEY_K) || IsKeyPressed(KEY_ESCAPE))
                    {
                        if (pauseMenu.page == PausePage::Items &&
                            pauseMenu.itemTargeting)
                        {
                            pauseMenu.itemTargeting = false;
                            pauseMenu.message.clear();
                        }
                        else if (pauseMenu.page == PausePage::Equip &&
                            pauseMenu.equipStep > 0)
                        {
                            pauseMenu.equipStep--;
                            pauseMenu.message.clear();
                        }
                        else
                        {
                            pauseMenu.page = PausePage::Root;
                            pauseMenu.message.clear();
                        }
                    }
                    else if (IsKeyPressed(KEY_P) || IsKeyPressed(KEY_TAB))
                    {
                        pauseOpen = false;
                    }
                    else if (pauseMenu.page == PausePage::Items)
                    {
                        if (pauseMenu.itemTargeting)
                        {
                            const int memberCount =
                                static_cast<int>(party.Members().size());
                            const ItemCategory category = static_cast<ItemCategory>(
                                pauseMenu.itemCategory);
                            std::vector<const ItemStack*> items =
                                ItemStacksInCategory(inventory, category);
                            const bool reviving = !items.empty() &&
                                pauseMenu.itemIndex >= 0 &&
                                pauseMenu.itemIndex < static_cast<int>(items.size()) &&
                                ItemRevives(items[pauseMenu.itemIndex]->type);

                            if (IsKeyPressed(KEY_UP) || IsKeyPressed(KEY_W))
                            {
                                for (int i = 0; i < memberCount; i++)
                                {
                                    pauseMenu.targetIndex = (pauseMenu.targetIndex +
                                        memberCount - 1) % memberCount;

                                    if (reviving
                                        ? party.Members()[pauseMenu.targetIndex].hp <= 0
                                        : party.Members()[pauseMenu.targetIndex].hp > 0)
                                        break;
                                }
                            }

                            if (IsKeyPressed(KEY_DOWN) || IsKeyPressed(KEY_S))
                            {
                                for (int i = 0; i < memberCount; i++)
                                {
                                    pauseMenu.targetIndex = (pauseMenu.targetIndex + 1) %
                                        memberCount;

                                    if (reviving
                                        ? party.Members()[pauseMenu.targetIndex].hp <= 0
                                        : party.Members()[pauseMenu.targetIndex].hp > 0)
                                        break;
                                }
                            }

                            if (IsKeyPressed(KEY_ENTER) || IsKeyPressed(KEY_SPACE) ||
                                IsKeyPressed(KEY_J))
                                usePauseItem(pauseMenu.targetIndex);
                        }
                        else
                        {
                            if (IsKeyPressed(KEY_A) || IsKeyPressed(KEY_LEFT))
                            {
                                pauseMenu.itemCategory =
                                    (pauseMenu.itemCategory + 3) % 4;
                                pauseMenu.itemIndex = 0;
                                pauseMenu.message.clear();
                            }

                            if (IsKeyPressed(KEY_D) || IsKeyPressed(KEY_RIGHT))
                            {
                                pauseMenu.itemCategory =
                                    (pauseMenu.itemCategory + 1) % 4;
                                pauseMenu.itemIndex = 0;
                                pauseMenu.message.clear();
                            }

                            const ItemCategory category = static_cast<ItemCategory>(
                                pauseMenu.itemCategory);
                            std::vector<const ItemStack*> items =
                                ItemStacksInCategory(inventory, category);
                            const int itemCount = static_cast<int>(items.size());

                            if (itemCount > 0)
                            {
                                if (IsKeyPressed(KEY_UP) || IsKeyPressed(KEY_W))
                                    pauseMenu.itemIndex = (pauseMenu.itemIndex +
                                        itemCount - 1) % itemCount;

                                if (IsKeyPressed(KEY_DOWN) || IsKeyPressed(KEY_S))
                                    pauseMenu.itemIndex = (pauseMenu.itemIndex + 1) %
                                        itemCount;
                            }
                            else
                            {
                                pauseMenu.itemIndex = 0;
                            }

                            if (IsKeyPressed(KEY_ENTER) || IsKeyPressed(KEY_SPACE) ||
                                IsKeyPressed(KEY_J))
                            {
                                if (itemCount == 0)
                                {
                                    pauseMenu.message = "No items in this category.";
                                }
                                else if (category != ItemCategory::Healing)
                                {
                                    pauseMenu.message = "Only healing items can be used here.";
                                }
                                else
                                {
                                    if (pauseMenu.itemIndex < 0 ||
                                        pauseMenu.itemIndex >= itemCount)
                                        pauseMenu.itemIndex = 0;

                                    const ItemType type =
                                        items[pauseMenu.itemIndex]->type;
                                    const bool reviving = ItemRevives(type);
                                    const int memberCount = static_cast<int>(
                                        party.Members().size());

                                    if (reviving)
                                    {
                                        int fallen = -1;

                                        for (int i = 0; i < memberCount; i++)
                                        {
                                            if (party.Members()[i].hp <= 0)
                                            {
                                                fallen = i;
                                                break;
                                            }
                                        }

                                        if (fallen < 0)
                                        {
                                            pauseMenu.message =
                                                "No fallen ally to revive.";
                                        }
                                        else
                                        {
                                            pauseMenu.itemTargeting = true;
                                            pauseMenu.targetIndex = fallen;
                                            pauseMenu.message = "Choose a fallen ally.";
                                        }
                                    }
                                    else
                                    {
                                        pauseMenu.itemTargeting = true;
                                        pauseMenu.targetIndex = pauseMenu.memberIndex;

                                        if (party.Members()[pauseMenu.targetIndex].hp <= 0)
                                        {
                                            for (int i = 0; i < memberCount; i++)
                                            {
                                                if (party.Members()[i].hp > 0)
                                                {
                                                    pauseMenu.targetIndex = i;
                                                    break;
                                                }
                                            }
                                        }

                                        pauseMenu.message = "Choose an ally.";
                                    }
                                }
                            }
                        }
                    }
                    else if (pauseMenu.page == PausePage::Equip)
                    {
                        const int memberCount = static_cast<int>(party.Members().size());

                        if (pauseMenu.equipStep == 0)
                        {
                            if (IsKeyPressed(KEY_UP) || IsKeyPressed(KEY_W))
                                pauseMenu.memberIndex = (pauseMenu.memberIndex +
                                    memberCount - 1) % memberCount;

                            if (IsKeyPressed(KEY_DOWN) || IsKeyPressed(KEY_S))
                                pauseMenu.memberIndex = (pauseMenu.memberIndex + 1) %
                                    memberCount;

                            if (IsKeyPressed(KEY_ENTER) || IsKeyPressed(KEY_SPACE) ||
                                IsKeyPressed(KEY_J))
                            {
                                pauseMenu.equipStep = 1;
                                pauseMenu.equipSlot = 0;
                                pauseMenu.message.clear();
                            }
                        }
                        else if (pauseMenu.equipStep == 1)
                        {
                            if (IsKeyPressed(KEY_UP) || IsKeyPressed(KEY_W))
                                pauseMenu.equipSlot = (pauseMenu.equipSlot + 2) % 3;

                            if (IsKeyPressed(KEY_DOWN) || IsKeyPressed(KEY_S))
                                pauseMenu.equipSlot = (pauseMenu.equipSlot + 1) % 3;

                            if (IsKeyPressed(KEY_ENTER) || IsKeyPressed(KEY_SPACE) ||
                                IsKeyPressed(KEY_J))
                            {
                                pauseMenu.equipStep = 2;
                                centerEquipmentChoice();
                                pauseMenu.message.clear();
                            }
                        }
                        else
                        {
                            const EquipSlot slot = static_cast<EquipSlot>(
                                pauseMenu.equipSlot);
                            std::vector<EquipmentId> options = EquipmentOptions(
                                party.Members()[pauseMenu.memberIndex], slot,
                                inventory);
                            const int optionCount = static_cast<int>(options.size());

                            if (optionCount > 0)
                            {
                                if (IsKeyPressed(KEY_UP) || IsKeyPressed(KEY_W))
                                    pauseMenu.equipChoice = (pauseMenu.equipChoice +
                                        optionCount - 1) % optionCount;

                                if (IsKeyPressed(KEY_DOWN) || IsKeyPressed(KEY_S))
                                    pauseMenu.equipChoice = (pauseMenu.equipChoice + 1) %
                                        optionCount;
                            }
                            else
                            {
                                pauseMenu.equipChoice = 0;
                            }

                            if (IsKeyPressed(KEY_ENTER) || IsKeyPressed(KEY_SPACE) ||
                                IsKeyPressed(KEY_J))
                                applyEquipment();
                        }
                    }
                    else if (pauseMenu.page == PausePage::Member ||
                        pauseMenu.page == PausePage::Skills)
                    {
                        const int memberCount = static_cast<int>(party.Members().size());

                        if (IsKeyPressed(KEY_UP) || IsKeyPressed(KEY_W))
                            pauseMenu.memberIndex = (pauseMenu.memberIndex +
                                memberCount - 1) % memberCount;

                        if (IsKeyPressed(KEY_DOWN) || IsKeyPressed(KEY_S))
                            pauseMenu.memberIndex = (pauseMenu.memberIndex + 1) %
                                memberCount;
                    }
                }
            }
            else if (pendingBattle)
            {
                ball.UpdateVisual();
                pendingBattleTimer -= GetFrameTime();

                if (pendingBattleTimer <= 0.0f)
                {
                    pendingBattle = false;
                    battle.reset(new Battle(party, inventory, dungeonFloor, pendingAmbush));
                    pendingAmbush = false;
                }
            }
            else
            {
                if (IsKeyPressed(KEY_F9))
                {
                    dungeonFloor = 25;
                    loadDungeon();
                }
                else if (IsKeyPressed(KEY_P) || IsKeyPressed(KEY_ESCAPE) ||
                    IsKeyPressed(KEY_TAB))
                {
                    pauseOpen = true;
                    pauseMenu.page = PausePage::Root;
                    pauseMenu.menuIndex = 0;
                    pauseMenu.message.clear();
                }
                else if (IsKeyPressed(KEY_I))
                {
                    pauseOpen = true;
                    pauseMenu.page = PausePage::Items;
                    pauseMenu.itemIndex = 0;
                    pauseMenu.itemTargeting = false;
                    pauseMenu.message.clear();
                }
                else
                {
                    const int previousX = ball.GetGridX();
                    const int previousY = ball.GetGridY();

                    std::vector<std::pair<int, int>> blockedCells;

                    for (const Enemy& foe : enemies)
                    {
                        if (foe.IsActive())
                            blockedCells.emplace_back(foe.GetGridX(), foe.GetGridY());
                    }

                    for (const GameMap::Chest& chest : map.GetChests())
                    {
                        if (!chest.opened)
                            blockedCells.emplace_back(chest.x, chest.y);
                    }

                    ball.Update(map, blockedCells);
                    map.Reveal(ball.GetGridX(), ball.GetGridY(), 7);

                    const int stepX = (ball.GetGridX() > previousX) ? 1
                        : ((ball.GetGridX() < previousX) ? -1 : 0);
                    const int stepY = (ball.GetGridY() > previousY) ? 1
                        : ((ball.GetGridY() < previousY) ? -1 : 0);

                    int cellX = previousX;
                    int cellY = previousY;
                    bool reachedExit = (cellX == map.GetExitX() && cellY == map.GetExitY());

                    while (cellX != ball.GetGridX() || cellY != ball.GetGridY())
                    {
                        cellX += stepX;
                        cellY += stepY;

                        if (cellX == map.GetExitX() && cellY == map.GetExitY())
                            reachedExit = true;
                    }

                    if (reachedExit)
                    {
                        tryDescend();
                    }
                    else
                    {
                        int exitX = 0;
                        int exitY = 0;

                        if (ball.ConsumeExit(exitX, exitY))
                            tryDescend();
                    }

                    if (dungeonFloor % 5 != 0)
                    {
                        for (Enemy& foe : enemies)
                        {
                            if (foe.IsActive())
                                foe.Update(ball.GetGridX(), ball.GetGridY(), map);
                        }
                    }

                    encounterEnemyIndex = -1;

                    for (int i = 0; i < static_cast<int>(enemies.size()); i++)
                    {
                        const Enemy& foe = enemies[i];

                        if (foe.IsActive() &&
                            foe.GetGridX() == ball.GetGridX() &&
                            foe.GetGridY() == ball.GetGridY())
                        {
                            encounterEnemyIndex = i;
                            pendingBattle = true;
                            pendingAmbush = true;
                            pendingBattleTimer = UI::slashDuration;
                            Audio::Play(Audio::Effect::Ambushed);
                            break;
                        }
                    }

                    bool chestInteracted = false;

                    if (!pendingBattle && IsKeyPressed(KEY_J))
                    {
                        const int directions[5][2] = {
                            { ball.GetFacingX(), ball.GetFacingY() },
                            { 0, -1 },
                            { 1, 0 },
                            { 0, 1 },
                            { -1, 0 }
                        };

                        for (const auto& direction : directions)
                        {
                            GameMap::ChestReward reward;

                            if (!map.TryOpenChest(
                                ball.GetGridX() + direction[0],
                                ball.GetGridY() + direction[1],
                                inventory, reward))
                                continue;

                            itemNotice = DescribeChestReward(reward);
                            itemNoticeTimer = 2.6f;
                            Audio::Play(Audio::Effect::PickUp);
                            chestInteracted = true;
                            break;
                        }
                    }

                    if (!pendingBattle && !chestInteracted &&
                        (IsKeyPressed(KEY_SPACE) || IsKeyPressed(KEY_J)))
                    {
                        const AttackPlan plan = MakeAttackPlan(ball, enemies, map);
                        Audio::Play(plan.willHit
                            ? Audio::Effect::SlashHit
                            : Audio::Effect::Slash);

                        ball.Dash(plan.dashCells, map);
                        map.Reveal(ball.GetGridX(), ball.GetGridY(), 7);

                        if (plan.reach > 0)
                            ui.StartSlash(plan.targetX, plan.targetY);

                        if (plan.willHit)
                        {
                            encounterEnemyIndex = plan.targetIndex;
                            pendingBattle = true;
                            pendingAmbush = false;
                            pendingBattleTimer = UI::slashDuration;
                        }
                    }
                }
            }
        }
        else
        {
            const Battle::Phase previousPhase = battle->GetPhase();
            battle->Update();

            if (previousPhase != Battle::Phase::Victory &&
                battle->GetPhase() == Battle::Phase::Victory)
                Audio::Play(Audio::Effect::Victory);

            if (battle->IsFinished())
            {
                if (battle->WasEscaped())
                {
                    // Escaped: the encounter remains in the overworld.
                }
                else if (battle->PlayerWon())
                {
                    if (encounterEnemyIndex >= 0 &&
                        encounterEnemyIndex < static_cast<int>(enemies.size()))
                    {
                        enemies[encounterEnemyIndex].SetActive(false);
                    }

                    party.GainXp(battle->GetXpReward());
                    party.AddMoney(battle->GetMoneyReward());

                    if (battle->GetItemReward() > 0)
                        inventory.Add(ItemType::Potion, battle->GetItemReward());

                    if (battle->HasEquipmentReward())
                        inventory.AddEquipment(battle->GetEquipmentReward(), 1);

                    party.ReviveFallenOneHp();
                }
                else
                {
                    party.RestoreAll();
                }

                battle.reset();

                if (encounterEnemyIndex >= 0 &&
                    encounterEnemyIndex < static_cast<int>(enemies.size()))
                {
                    Enemy& foe = enemies[encounterEnemyIndex];

                    if (foe.IsActive() &&
                        foe.GetGridX() == ball.GetGridX() &&
                        foe.GetGridY() == ball.GetGridY())
                    {
                        int enemyX = ball.GetGridX();
                        int enemyY = ball.GetGridY();

                        if (map.FindFreeCell(enemyX, enemyY,
                            ball.GetGridX(), ball.GetGridY(), 8))
                        {
                            foe.Reset(enemyX, enemyY,
                                GetEnemyDef(foe.GetKind()).hp);
                        }
                        else
                        {
                            foe.SetActive(false);
                        }
                    }
                }

                encounterEnemyIndex = -1;
            }
        }

        if (state == AppState::Playing)
        {
            updateOverworldCamera(GetFrameTime());
            snapCamera = false;
        }

        BeginDrawing();

        if (!battle)
        {
            ui.DrawOverworld(ball, enemies, party, map, pendingBattle,
                dungeonFloor, !pauseOpen, overworldCamera);

            if (!pauseOpen && itemNoticeTimer > 0.0f && !itemNotice.empty())
                ui.DrawItemNotification(itemNotice.c_str(), itemNoticeTimer);

            if (pauseOpen)
                ui.DrawPauseMenu(party, inventory, pauseMenu, dungeonFloor);
        }
        else
        {
            ui.DrawBattle(*battle);
        }

        EndDrawing();
    }

    Music* activeMusic = musicForTrack(activeBackgroundTrack);
    if (activeMusic != nullptr && activeMusic->frameCount > 0)
        StopMusicStream(*activeMusic);

    if (homeMusic.frameCount > 0)
        UnloadMusicStream(homeMusic);
    if (dungeonMusic.frameCount > 0)
        UnloadMusicStream(dungeonMusic);
    if (battleMusic.frameCount > 0)
        UnloadMusicStream(battleMusic);

    Audio::Unload();
    CloseAudioDevice();

    CloseWindow();
}

