#pragma once

#include <vector>
#include <raylib.h>
#include "inventory.h"

class GameMap
{
public:
    static constexpr int Cols = 48;
    static constexpr int Rows = 27;
    static constexpr int TileSize = 40;

    struct ChestReward
    {
        bool isEquipment;
        ItemType item;
        EquipmentId equipment;
        int quantity;
    };

    struct Chest
    {
        int x;
        int y;
        ChestReward reward;
        bool opened;
    };

    void Generate(int& spawnX, int& spawnY, bool bossFloor = false);

    int GetExitX() const;
    int GetExitY() const;
    const std::vector<Chest>& GetChests() const;

    bool IsInside(int x, int y) const;
    bool IsWall(int x, int y) const;
    bool IsExplored(int x, int y) const;
    void Reveal(int x, int y, int radius = 1);
    bool TryOpenChest(int x, int y, Inventory& inventory, ChestReward& reward);
    bool FindFreeCell(int& x, int& y, int avoidX, int avoidY, int minDistance) const;

    void Draw() const;
    void Draw(Texture2D tileset) const;
    void Draw(Texture2D tileset, Texture2D floorDetails) const;

private:
    enum class Tile { Floor, Wall };

    struct Room
    {
        int x;
        int y;
        int w;
        int h;
    };

    void CarveRoom(const Room& room);
    void CarveCorridor(int fromX, int fromY, int toX, int toY);
    void GenerateBossLayout(int& outSpawnX, int& outSpawnY);
    bool HasChestAt(int x, int y) const;

    Tile tiles[Rows][Cols];
    bool explored[Rows][Cols];
    std::vector<Chest> chests;
    int spawnX;
    int spawnY;
    int exitX;
    int exitY;
};
