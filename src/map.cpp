#include "map.h"
#include "theme.h"

#include <raylib.h>
#include <cstdlib>

namespace
{
    GameMap::ChestReward RollChestReward()
    {
        const int roll = GetRandomValue(0, 99);

        if (roll < 50)
        {
            const EquipmentId* ids = AllEquipmentIds();
            const int count = AllEquipmentCount();
            const EquipmentId id = ids[GetRandomValue(0, count - 1)];

            return GameMap::ChestReward{
                true, ItemType::Herb, id, 1
            };
        }

        if (roll < 85)
        {
            return GameMap::ChestReward{
                false, ItemType::Potion, EquipmentId::None, 2
            };
        }

        return GameMap::ChestReward{
            false, ItemType::Revive, EquipmentId::None, 1
        };
    }
}

void GameMap::CarveRoom(const Room& room)
{
    for (int y = room.y; y < room.y + room.h; y++)
    {
        for (int x = room.x; x < room.x + room.w; x++)
            tiles[y][x] = Tile::Floor;
    }
}

void GameMap::CarveCorridor(int fromX, int fromY, int toX, int toY)
{
    int x = fromX;
    int y = fromY;

    const bool horizontalFirst = (GetRandomValue(0, 1) == 0);

    if (horizontalFirst)
    {
        while (x != toX)
        {
            tiles[y][x] = Tile::Floor;
            x += (toX > x) ? 1 : -1;
        }

        while (y != toY)
        {
            tiles[y][x] = Tile::Floor;
            y += (toY > y) ? 1 : -1;
        }
    }
    else
    {
        while (y != toY)
        {
            tiles[y][x] = Tile::Floor;
            y += (toY > y) ? 1 : -1;
        }

        while (x != toX)
        {
            tiles[y][x] = Tile::Floor;
            x += (toX > x) ? 1 : -1;
        }
    }

    tiles[y][x] = Tile::Floor;
}

void GameMap::Generate(int& outSpawnX, int& outSpawnY, bool bossFloor)
{
    for (int y = 0; y < Rows; y++)
    {
        for (int x = 0; x < Cols; x++)
            tiles[y][x] = Tile::Wall;
    }

    chests.clear();

    for (int y = 0; y < Rows; y++)
    {
        for (int x = 0; x < Cols; x++)
            explored[y][x] = false;
    }

    if (bossFloor)
    {
        GenerateBossLayout(outSpawnX, outSpawnY);
        return;
    }

    std::vector<Room> rooms;
    const int targetRooms = GetRandomValue(6, 9);

    for (int attempt = 0; attempt < 300 && static_cast<int>(rooms.size()) < targetRooms; attempt++)
    {
        Room room;

        room.w = GetRandomValue(6, 11);
        room.h = GetRandomValue(4, 7);
        room.x = GetRandomValue(1, Cols - room.w - 2);
        room.y = GetRandomValue(3, Rows - room.h - 3);

        bool overlaps = false;

        for (const Room& other : rooms)
        {
            if (room.x - 2 <= other.x + other.w && room.x + room.w + 2 >= other.x &&
                room.y - 2 <= other.y + other.h && room.y + room.h + 2 >= other.y)
            {
                overlaps = true;
                break;
            }
        }

        if (overlaps) continue;

        rooms.push_back(room);
        CarveRoom(room);
    }

    if (rooms.size() < 2)
    {
        rooms.clear();

        Room first = { 2, 3, 12, 7 };
        Room second = { Cols - 14, Rows - 10, 12, 7 };

        rooms.push_back(first);
        rooms.push_back(second);

        CarveRoom(first);
        CarveRoom(second);
        CarveCorridor(first.x + first.w / 2, first.y + first.h / 2,
            second.x + second.w / 2, second.y + second.h / 2);
    }
    else
    {
        for (int i = 1; i < static_cast<int>(rooms.size()); i++)
        {
            const Room& previous = rooms[i - 1];
            const Room& current = rooms[i];

            CarveCorridor(previous.x + previous.w / 2, previous.y + previous.h / 2,
                current.x + current.w / 2, current.y + current.h / 2);
        }
    }

    const Room& startRoom = rooms[0];
    spawnX = startRoom.x + startRoom.w / 2;
    spawnY = startRoom.y + startRoom.h / 2;

    int bestRoom = 1;
    int bestDistance = -1;

    for (int i = 1; i < static_cast<int>(rooms.size()); i++)
    {
        const Room& room = rooms[i];
        const int centerX = room.x + room.w / 2;
        const int centerY = room.y + room.h / 2;
        const int distance = std::abs(centerX - spawnX) + std::abs(centerY - spawnY);

        if (distance > bestDistance)
        {
            bestDistance = distance;
            bestRoom = i;
        }
    }

    const Room& exitRoom = rooms[bestRoom];
    exitX = exitRoom.x + exitRoom.w / 2;
    exitY = exitRoom.y + exitRoom.h / 2;

    for (int dy = -1; dy <= 1; dy++)
    {
        for (int dx = -1; dx <= 1; dx++)
        {
            const int x = spawnX + dx;
            const int y = spawnY + dy;

            if (IsInside(x, y))
                tiles[y][x] = Tile::Floor;
        }
    }

    const int chestCount = GetRandomValue(1, 3);
    int placedChests = 0;

    for (int attempt = 0;
        attempt < 400 && placedChests < chestCount; attempt++)
    {
        const Room& room = rooms[GetRandomValue(
            0, static_cast<int>(rooms.size()) - 1)];

        if (room.w < 4 || room.h < 4)
            continue;

        const int chestX = GetRandomValue(room.x + 1, room.x + room.w - 2);
        const int chestY = GetRandomValue(room.y + 1, room.y + room.h - 2);

        if (chestX == spawnX && chestY == spawnY) continue;
        if (chestX == exitX && chestY == exitY) continue;
        if (HasChestAt(chestX, chestY)) continue;

        int openNeighbors = 0;
        if (!IsWall(chestX - 1, chestY)) openNeighbors++;
        if (!IsWall(chestX + 1, chestY)) openNeighbors++;
        if (!IsWall(chestX, chestY - 1)) openNeighbors++;
        if (!IsWall(chestX, chestY + 1)) openNeighbors++;

        if (openNeighbors < 3) continue;

        chests.push_back(Chest{
            chestX, chestY, RollChestReward(), false
        });
        placedChests++;
    }

    outSpawnX = spawnX;
    outSpawnY = spawnY;
}

void GameMap::GenerateBossLayout(int& outSpawnX, int& outSpawnY)
{
    CarveRoom({ 14, 4, 20, 20 });
    CarveRoom({ 2, 11, 8, 6 });
    CarveRoom({ 36, 8, 10, 11 });
    CarveRoom({ 35, 1, 8, 5 });

    CarveCorridor(9, 13, 14, 13);
    CarveCorridor(33, 13, 36, 13);
    CarveCorridor(38, 5, 38, 8);

    spawnX = 41;
    spawnY = 13;
    exitX = 5;
    exitY = 13;

    chests.push_back(Chest{ 37, 3, RollChestReward(), false });

    outSpawnX = spawnX;
    outSpawnY = spawnY;
}

int GameMap::GetExitX() const
{
    return exitX;
}

int GameMap::GetExitY() const
{
    return exitY;
}

bool GameMap::IsInside(int x, int y) const
{
    return x >= 0 && x < Cols && y >= 0 && y < Rows;
}

bool GameMap::IsWall(int x, int y) const
{
    if (!IsInside(x, y)) return true;

    return tiles[y][x] == Tile::Wall;
}

bool GameMap::IsExplored(int x, int y) const
{
    if (!IsInside(x, y)) return false;

    return explored[y][x];
}

void GameMap::Reveal(int x, int y, int radius)
{
    for (int dy = -radius; dy <= radius; dy++)
    {
        for (int dx = -radius; dx <= radius; dx++)
        {
            const int revealX = x + dx;
            const int revealY = y + dy;

            if (IsInside(revealX, revealY))
                explored[revealY][revealX] = true;
        }
    }
}

bool GameMap::HasChestAt(int x, int y) const
{
    for (const Chest& chest : chests)
    {
        if (chest.x == x && chest.y == y) return true;
    }

    return false;
}

const std::vector<GameMap::Chest>& GameMap::GetChests() const
{
    return chests;
}

bool GameMap::TryOpenChest(int x, int y, Inventory& inventory, ChestReward& reward)
{
    for (Chest& chest : chests)
    {
        if (chest.x != x || chest.y != y) continue;
        if (chest.opened) return false;

        chest.opened = true;
        reward = chest.reward;

        if (reward.isEquipment)
            inventory.AddEquipment(reward.equipment, reward.quantity);
        else
            inventory.Add(reward.item, reward.quantity);

        return true;
    }

    return false;
}

bool GameMap::FindFreeCell(int& x, int& y, int avoidX, int avoidY, int minDistance) const
{
    for (int attempt = 0; attempt < 600; attempt++)
    {
        const int candidateX = GetRandomValue(0, Cols - 1);
        const int candidateY = GetRandomValue(0, Rows - 1);

        if (IsWall(candidateX, candidateY)) continue;
        if (HasChestAt(candidateX, candidateY)) continue;
        if (candidateX == avoidX && candidateY == avoidY) continue;
        if (candidateX == exitX && candidateY == exitY) continue;
        if (candidateX == spawnX && candidateY == spawnY) continue;

        if (std::abs(candidateX - avoidX) + std::abs(candidateY - avoidY) < minDistance)
            continue;

        x = candidateX;
        y = candidateY;
        return true;
    }

    for (int cy = 0; cy < Rows; cy++)
    {
        for (int cx = 0; cx < Cols; cx++)
        {
            if (IsWall(cx, cy)) continue;
            if (HasChestAt(cx, cy)) continue;
            if (cx == avoidX && cy == avoidY) continue;
            if (cx == exitX && cy == exitY) continue;
            if (cx == spawnX && cy == spawnY) continue;

            x = cx;
            y = cy;
            return true;
        }
    }

    x = avoidX;
    y = avoidY;
    return false;
}

void GameMap::Draw() const
{
    Draw(Texture2D{}, Texture2D{});
}

void GameMap::Draw(Texture2D tileset) const
{
    Draw(tileset, Texture2D{});
}

void GameMap::Draw(Texture2D tileset, Texture2D floorDetails) const
{
    const bool textured = tileset.id > 0;
    const float sourceSize = 16.0f;
    const Rectangle floorSource = {
        1 * sourceSize, 6 * sourceSize, sourceSize, sourceSize
    };
    const Rectangle detailSources[4] = {
        { 4 * sourceSize, 13 * sourceSize, sourceSize, sourceSize },
        { 6 * sourceSize, 13 * sourceSize, sourceSize, sourceSize },
        { 1 * sourceSize, 13 * sourceSize, sourceSize, sourceSize },
        { 3 * sourceSize, 14 * sourceSize, sourceSize, sourceSize }
    };

    for (int y = 0; y < Rows; y++)
    {
        for (int x = 0; x < Cols; x++)
        {
            const int px = x * TileSize;
            const int py = y * TileSize;

            if (textured)
            {
                const Rectangle destination = {
                    static_cast<float>(px), static_cast<float>(py),
                    static_cast<float>(TileSize), static_cast<float>(TileSize)
                };

                if (tiles[y][x] == Tile::Floor)
                {
                    DrawTexturePro(tileset, floorSource, destination,
                        { 0.0f, 0.0f }, 0.0f, WHITE);

                    if (floorDetails.id > 0 &&
                        ((x * 29 + y * 53) % 11 == 0))
                    {
                        const int detail = (x * 7 + y * 11) & 3;
                        DrawTexturePro(floorDetails, detailSources[detail],
                            destination, { 0.0f, 0.0f }, 0.0f,
                            Fade(WHITE, 0.20f));
                    }

                    const Color seam = Fade(Theme::Ink, 0.08f);
                    DrawRectangle(px, py, TileSize, 1, seam);
                    DrawRectangle(px, py, 1, TileSize, seam);
                }
                else
                {
                    const Color wallBase = { 38, 36, 52, 255 };
                    const Color mortar = { 60, 55, 80, 255 };

                    DrawRectangle(px, py, TileSize, TileSize, wallBase);

                    for (int row = 0; row < 4; row++)
                    {
                        const int lineY = py + row * 10;
                        const int offset = (row & 1) ? 10 : 0;

                        DrawRectangle(px, lineY, TileSize, 1, mortar);
                        DrawRectangle(px + offset, lineY, 1, 10, mortar);
                        DrawRectangle(px + offset + 20, lineY, 1, 10, mortar);
                    }
                }
            }
            else if (tiles[y][x] == Tile::Wall)
            {
                DrawRectangle(px, py, TileSize, TileSize, Theme::Wall);
            }
        }
    }

    if (textured)
    {
        for (int y = 0; y < Rows; y++)
        {
            for (int x = 0; x < Cols; x++)
            {
                if (tiles[y][x] != Tile::Floor) continue;

                const int px = x * TileSize;
                const int py = y * TileSize;
                const Color shadow = Fade(BLACK, 0.22f);

                if (IsInside(x, y - 1) && IsWall(x, y - 1))
                    DrawRectangle(px, py, TileSize, 6, shadow);
                if (IsInside(x, y + 1) && IsWall(x, y + 1))
                    DrawRectangle(px, py + TileSize - 6, TileSize, 6, shadow);
                if (IsInside(x - 1, y) && IsWall(x - 1, y))
                    DrawRectangle(px, py, 6, TileSize, shadow);
                if (IsInside(x + 1, y) && IsWall(x + 1, y))
                    DrawRectangle(px + TileSize - 6, py, 6, TileSize, shadow);
            }
        }
    }

    for (int y = 0; y < Rows; y++)
    {
        for (int x = 0; x < Cols; x++)
        {
            if (tiles[y][x] != Tile::Wall) continue;

            const int px = x * TileSize;
            const int py = y * TileSize;
            const Color trim = textured
                ? Fade(Theme::Muted, 0.50f) : Theme::Muted;

            if (IsInside(x, y - 1) && !IsWall(x, y - 1))
                DrawRectangle(px, py, TileSize, 3, trim);

            if (IsInside(x, y + 1) && !IsWall(x, y + 1))
                DrawRectangle(px, py + TileSize - 3, TileSize, 3, trim);

            if (IsInside(x - 1, y) && !IsWall(x - 1, y))
                DrawRectangle(px, py, 3, TileSize, trim);

            if (IsInside(x + 1, y) && !IsWall(x + 1, y))
                DrawRectangle(px + TileSize - 3, py, 3, TileSize, trim);
        }
    }

    const int exitPx = exitX * TileSize;
    const int exitPy = exitY * TileSize;

    DrawRectangle(exitPx + 6, exitPy + 6, TileSize - 12, TileSize - 12, Theme::Burgundy);
    DrawRectangleLinesEx(
        { static_cast<float>(exitPx) + 6.0f, static_cast<float>(exitPy) + 6.0f,
          static_cast<float>(TileSize) - 12.0f, static_cast<float>(TileSize) - 12.0f },
        2.0f, Theme::Gold);

    for (int step = 0; step < 3; step++)
    {
        DrawRectangle(exitPx + 11 + step * 3, exitPy + 27 - step * 6,
            18 - step * 4, 3, Theme::Gold);
    }

}

