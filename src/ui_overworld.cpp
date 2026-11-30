#include "ui.h"
#include "ui_internal.h"
#include "theme.h"
#include <raylib.h>
using namespace UiInternal;

namespace
{
    void DrawHudText(const char* text, int x, int y, int size, Color color,
        bool bold = false)
    {
        UiDrawText(text, x + 1, y + 2, size, Fade(BLACK, 0.75f), bold);
        UiDrawText(text, x, y, size, color, bold);
    }

    void DrawHudTextCentered(const char* text, int centerX, int y, int size,
        Color color, bool bold = false)
    {
        DrawHudText(text, centerX - UiMeasureText(text, size, bold) / 2, y,
            size, color, bold);
    }
}

AttackPlan MakeAttackPlan(const Ball& ball,
    const std::vector<Enemy>& enemies, const GameMap& map)
{
    const int dash = ball.IsRunning() ? 2 : (ball.IsMoving() ? 1 : 0);
    const int maxReach = dash + 1;

    int effectiveReach = 0;
    int hitDistance = 0;
    int hitIndex = -1;

    for (int d = 1; d <= maxReach; d++)
    {
        const int checkX = ball.GetGridX() + ball.GetFacingX() * d;
        const int checkY = ball.GetGridY() + ball.GetFacingY() * d;

        if (!map.IsInside(checkX, checkY)) break;
        if (map.IsWall(checkX, checkY)) break;

        bool chestBlocks = false;

        for (const GameMap::Chest& chest : map.GetChests())
        {
            if (!chest.opened &&
                chest.x == checkX && chest.y == checkY)
            {
                chestBlocks = true;
                break;
            }
        }

        if (chestBlocks) break;

        effectiveReach = d;

        for (int i = 0; i < static_cast<int>(enemies.size()); i++)
        {
            const Enemy& enemy = enemies[i];

            if (enemy.IsActive() &&
                enemy.GetGridX() == checkX &&
                enemy.GetGridY() == checkY)
            {
                hitDistance = d;
                hitIndex = i;
                break;
            }
        }

        if (hitDistance > 0)
            break;
    }

    AttackPlan plan;
    plan.reach = effectiveReach;
    plan.willHit = hitDistance > 0;
    plan.targetIndex = (hitDistance > 0) ? hitIndex : -1;

    if (hitDistance > 0)
    {
        plan.dashCells = hitDistance - 1;
        if (plan.dashCells > dash) plan.dashCells = dash;

        plan.targetX = enemies[hitIndex].GetGridX();
        plan.targetY = enemies[hitIndex].GetGridY();
    }
    else
    {
        plan.dashCells = dash;
        if (plan.dashCells > effectiveReach - 1)
            plan.dashCells = (effectiveReach > 0) ? effectiveReach - 1 : 0;

        plan.targetX = ball.GetGridX() + ball.GetFacingX() * effectiveReach;
        plan.targetY = ball.GetGridY() + ball.GetFacingY() * effectiveReach;
    }

    return plan;
}

void UI::DrawOverworld(const Ball& ball, const std::vector<Enemy>& enemies,
    const Party& party, const GameMap& map, bool pendingBattle,
    int dungeonFloor, bool showHud, const Camera2D& camera) const
{
    ClearBackground({ 18, 17, 26, 255 });
    BeginMode2D(camera);
    map.Draw(DungeonTiles, DungeonFloorDetails);

    for (const GameMap::Chest& chest : map.GetChests())
    {
        const Texture2D texture = chest.opened ? ChestOpen : ChestClosed;
        const float px = chest.x * Ball::cellSize;
        const float py = chest.y * Ball::cellSize;
        const float size = 32.0f;
        const float offset = (Ball::cellSize - size) / 2.0f;

        if (texture.id > 0)
        {
            const Rectangle source = {
                0.0f, 0.0f, (float)texture.width, (float)texture.height
            };

            DrawTexturePro(texture, source,
                { px + offset, py + offset, size, size },
                { 0.0f, 0.0f }, 0.0f, WHITE);
        }
        else
        {
            DrawRectangle(static_cast<int>(px) + 6, static_cast<int>(py) + 13,
                28, 19, Theme::Burgundy);
            DrawRectangleLines(static_cast<int>(px) + 6, static_cast<int>(py) + 13,
                28, 19, Theme::Ink);

            if (chest.opened)
                DrawRectangle(static_cast<int>(px) + 6, static_cast<int>(py) + 5,
                    28, 7, Theme::Gold);
        }
    }

    bool anyActive = false;

    for (const Enemy& enemy : enemies)
    {
        if (enemy.IsActive())
        {
            anyActive = true;
            break;
        }
    }

    if (dungeonFloor % 5 == 0)
    {
        DrawCentered("SAFE AREA", 38 * 40 + 20, 2 * 40, 18,
            Fade(Theme::Muted, 0.85f));

        if (anyActive)
        {
            DrawCentered("SEALED", map.GetExitX() * 40 + 20,
                map.GetExitY() * 40 - 18, 16, Theme::Red);
        }
    }

    if (!pendingBattle)
        DrawAttackIndicator(ball, enemies, map);

    if (SpritesLoaded)
    {
        const float bx = ball.GetPixelX();
        const float by = ball.GetPixelY();
        const bool moving = ball.IsMoving();
        const int frame = moving
            ? static_cast<int>(GetTime() * 8.0f) % 4
            : 0;

        Texture2D texture = ElizaStand;
        bool flip = false;

        if (ball.GetFacingY() < 0)
        {
            texture = ElizaWalkUp[frame];
        }
        else if (ball.GetFacingY() == 0)
        {
            texture = ElizaWalkSide[frame];
            flip = (ball.GetFacingX() < 0);
        }
        else if (moving)
        {
            texture = ElizaWalkDown[frame];
        }

        Rectangle source = { 0.0f, 0.0f, 32.0f, 32.0f };

        if (flip)
        {
            source.x = 32.0f;
            source.width = -32.0f;
        }

        DrawTexturePro(texture, source,
            { bx - 25.0f, by - 25.0f, 50.0f, 50.0f },
            { 0.0f, 0.0f }, 0.0f, WHITE);

        for (int i = 0; i < static_cast<int>(enemies.size()); i++)
        {
            const Enemy& enemy = enemies[i];

            if (!enemy.IsActive()) continue;

            const float ex = enemy.GetPixelX();
            const float ey = enemy.GetPixelY();
            const EnemyAnimData& anim =
                EnemyAnims[static_cast<int>(enemy.GetKind())];

            if (anim.texture.id > 0 && anim.frameWidth > 0 &&
                anim.frameHeight > 0 && anim.frameCount > 0)
            {
                const int frame = static_cast<int>(GetTime() * 6.0f +
                    i * 0.7f) % anim.frameCount;
                const float maxSize = (dungeonFloor % 5 == 0) ? 100.0f : 46.0f;
                float scale = maxSize / (float)anim.frameWidth;

                if ((float)anim.frameHeight * scale > maxSize)
                    scale = maxSize / (float)anim.frameHeight;

                const float drawWidth = anim.frameWidth * scale;
                const float drawHeight = anim.frameHeight * scale;
                const Rectangle source = {
                    (float)(frame * anim.frameWidth),
                    0.0f,
                    (float)anim.frameWidth,
                    (float)anim.frameHeight
                };

                DrawTexturePro(anim.texture, source,
                    { ex - drawWidth / 2.0f, ey - drawHeight / 2.0f,
                      drawWidth, drawHeight },
                    { 0.0f, 0.0f }, 0.0f, WHITE);
            }
            else
            {
                DrawCircle(static_cast<int>(ex), static_cast<int>(ey), 15.0f,
                    Theme::Burgundy);
            }
        }
    }
    else
    {
        ball.Draw();

        for (const Enemy& enemy : enemies)
            enemy.Draw();
    }

    DrawSlash();
    EndMode2D();

    if (!showHud)
        return;

    const int width = GetScreenWidth();
    const int height = GetScreenHeight();

    const int vignette = 190;
    const Color edge = Fade(BLACK, 0.58f);
    const Color clear = BLANK;

    DrawRectangleGradientV(0, 0, width, vignette, edge, clear);
    DrawRectangleGradientV(0, height - vignette, width, vignette, clear, edge);
    DrawRectangleGradientH(0, 0, vignette, height, edge, clear);
    DrawRectangleGradientH(width - vignette, 0, vignette, height, clear, edge);

    DrawHudTextCentered(TextFormat("DUNGEON FLOOR %d", dungeonFloor),
        width / 2, 18, 18, Theme::Paper);

    DrawHudText("WASD  MOVE     SHIFT  RUN     SPACE  SLASH     J  OPEN     P / TAB  MENU     I  ITEMS",
        24, height - 36, 16, Fade(Theme::Paper, 0.90f));

    const int reach = ball.IsRunning() ? 3 : (ball.IsMoving() ? 2 : 1);
    const char* reachText = TextFormat("REACH  %d", reach);
    DrawHudText(reachText,
        width - UiMeasureText(reachText, 16) - 24, height - 36, 16,
        Fade(Theme::Paper, 0.90f));

    DrawMinimap(ball, map, enemies);
    DrawPartyStatus(party);
}

void UI::DrawMinimap(const Ball& ball, const GameMap& map,
    const std::vector<Enemy>& enemies) const
{
    const float radius = 138.0f;
    const float centerX = 184.0f;
    const float centerY = GetScreenHeight() - 205.0f;
    const Color fog = { 170, 167, 160, 255 };
    const Color floor = { 225, 222, 212, 255 };
    const Color ink = Theme::Ink;
    const float scale = 5.5f;
    const float mapWidth = GameMap::Cols * scale;
    const float mapHeight = GameMap::Rows * scale;
    const float mapLeft = centerX - mapWidth / 2.0f;
    const float mapTop = centerY - mapHeight / 2.0f;
    const float clipRadius = radius - 10.0f;
    const float clipRadiusSq = clipRadius * clipRadius;

    DrawCircle(static_cast<int>(centerX) + 5,
        static_cast<int>(centerY) + 7,
        static_cast<int>(radius) + 2, Fade(BLACK, 0.35f));
    DrawCircle(static_cast<int>(centerX), static_cast<int>(centerY),
        static_cast<int>(radius), fog);

    for (int y = 2; y < GameMap::Rows - 2; y++)
    {
        for (int x = 2; x < GameMap::Cols - 2; x++)
        {
            if (!map.IsExplored(x, y) || map.IsWall(x, y)) continue;

            const float cellCenterX = mapLeft + x * scale + scale / 2.0f;
            const float cellCenterY = mapTop + y * scale + scale / 2.0f;
            const float dx = cellCenterX - centerX;
            const float dy = cellCenterY - centerY;

            if (dx * dx + dy * dy > clipRadiusSq) continue;

            DrawRectangle(
                static_cast<int>(mapLeft + x * scale),
                static_cast<int>(mapTop + y * scale),
                static_cast<int>(scale + 1.0f),
                static_cast<int>(scale + 1.0f),
                floor);
        }
    }

    for (int y = 2; y < GameMap::Rows - 2; y++)
    {
        for (int x = 2; x < GameMap::Cols - 2; x++)
        {
            if (!map.IsExplored(x, y) || !map.IsWall(x, y)) continue;

            const bool boundary = !map.IsWall(x - 1, y) ||
                !map.IsWall(x + 1, y) ||
                !map.IsWall(x, y - 1) ||
                !map.IsWall(x, y + 1);

            if (!boundary) continue;

            const float cellCenterX = mapLeft + x * scale + scale / 2.0f;
            const float cellCenterY = mapTop + y * scale + scale / 2.0f;
            const float dx = cellCenterX - centerX;
            const float dy = cellCenterY - centerY;

            if (dx * dx + dy * dy > clipRadiusSq) continue;

            DrawRectangle(
                static_cast<int>(mapLeft + x * scale),
                static_cast<int>(mapTop + y * scale),
                static_cast<int>(scale + 1.0f),
                static_cast<int>(scale + 1.0f),
                Fade(ink, 0.92f));
        }
    }

    for (const GameMap::Chest& chest : map.GetChests())
    {
        if (!map.IsExplored(chest.x, chest.y)) continue;

        const float chestX = mapLeft + chest.x * scale + scale / 2.0f;
        const float chestY = mapTop + chest.y * scale + scale / 2.0f;
        const float dx = chestX - centerX;
        const float dy = chestY - centerY;

        if (dx * dx + dy * dy > clipRadiusSq) continue;

        const int markerX = static_cast<int>(chestX - 4.0f);
        const int markerY = static_cast<int>(chestY - 4.0f);

        DrawRectangle(markerX, markerY, 8, 8, Theme::Gold);
        DrawRectangleLines(markerX, markerY, 8, 8, ink);

        if (chest.opened)
        {
            DrawLineEx({ chestX - 4.0f, chestY - 4.0f },
                { chestX + 4.0f, chestY + 4.0f }, 1.5f, ink);
            DrawLineEx({ chestX - 4.0f, chestY + 4.0f },
                { chestX + 4.0f, chestY - 4.0f }, 1.5f, ink);
        }
    }

    const float exitX = mapLeft + map.GetExitX() * scale + scale / 2.0f;
    const float exitY = mapTop + map.GetExitY() * scale + scale / 2.0f;
    const float exitDx = exitX - centerX;
    const float exitDy = exitY - centerY;

    if (map.IsExplored(map.GetExitX(), map.GetExitY()) &&
        exitDx * exitDx + exitDy * exitDy <= clipRadiusSq)
    {
        DrawCircle(static_cast<int>(exitX), static_cast<int>(exitY), 4,
            Fade(ink, 0.90f));
        DrawCircle(static_cast<int>(exitX), static_cast<int>(exitY), 3,
            Theme::Gold);
    }

    for (const Enemy& enemy : enemies)
    {
        if (!enemy.IsActive()) continue;
        if (!map.IsExplored(enemy.GetGridX(), enemy.GetGridY())) continue;

        const float enemyX = mapLeft + enemy.GetGridX() * scale + scale / 2.0f;
        const float enemyY = mapTop + enemy.GetGridY() * scale + scale / 2.0f;
        const float dx = enemyX - centerX;
        const float dy = enemyY - centerY;

        if (dx * dx + dy * dy > clipRadiusSq) continue;

        DrawPoly({ enemyX, enemyY }, 4, 5.0f, 45.0f,
            Fade(ink, 0.90f));
        DrawPoly({ enemyX, enemyY }, 4, 3.5f, 45.0f,
            Color{ 224, 94, 62, 255 });
    }

    const float playerX = mapLeft + ball.GetGridX() * scale + scale / 2.0f;
    const float playerY = mapTop + ball.GetGridY() * scale + scale / 2.0f;
    const float playerDx = playerX - centerX;
    const float playerDy = playerY - centerY;

    if (playerDx * playerDx + playerDy * playerDy <= clipRadiusSq)
    {
        const float facingX = static_cast<float>(ball.GetFacingX());
        const float facingY = static_cast<float>(ball.GetFacingY());
        const Vector2 tip = {
            playerX + facingX * 12.0f, playerY + facingY * 12.0f
        };
        const Vector2 base = {
            playerX + facingX * 5.0f, playerY + facingY * 5.0f
        };
        const Vector2 side = { -facingY * 5.0f, facingX * 5.0f };

        DrawTriangle(tip,
            { base.x + side.x, base.y + side.y },
            { base.x - side.x, base.y - side.y }, WHITE);
        DrawTriangleLines(tip,
            { base.x + side.x, base.y + side.y },
            { base.x - side.x, base.y - side.y },
            Fade(ink, 0.80f));

        DrawCircle(static_cast<int>(playerX), static_cast<int>(playerY),
            5, ink);
        DrawCircle(static_cast<int>(playerX), static_cast<int>(playerY),
            3, Theme::Red);
    }

    DrawRing({ centerX, centerY }, radius - 2.0f, radius + 2.0f,
        0.0f, 360.0f, 64, ink);
    DrawRing({ centerX, centerY }, radius + 11.0f, radius + 14.0f,
        120.0f, 300.0f, 48, Fade(Theme::Muted, 0.90f));
}

void UI::DrawPartyStatus(const Party& party) const
{
    const float baseY = static_cast<float>(GetScreenHeight()) - 300.0f;
    const Vector2 partyStatusOffset = { 0.0f, 0.0f };

    const Vector2 elizaPosition = { 320.0f, baseY };
    const Vector2 aresPosition = { 340.0f, baseY + 54.0f };
    const Vector2 leoPosition = { 345.0f, baseY + 108.0f };
    const Vector2 troyPosition = { 330.0f, baseY + 162.0f };

    const Vector2 memberPositions[4] = {
        elizaPosition, aresPosition, leoPosition, troyPosition
    };

    const float nameOffsetX = 27.0f;
    const float barWidth = 180.0f;
    const int memberCount = static_cast<int>(party.Members().size());
    const int rowCount = (memberCount < 4) ? memberCount : 4;

    if (rowCount <= 0)
        return;

    for (int i = 0; i < rowCount; i++)
    {
        const Character& member = party.Members()[i];
        const float avatarCenterX = memberPositions[i].x + partyStatusOffset.x;
        const float centerY = memberPositions[i].y + partyStatusOffset.y;
        const float nameX = avatarCenterX + nameOffsetX;
        const Texture2D head = PartyHeads[i];

        if (head.id > 0)
        {
            const float maxWidth = 48.0f;
            const float maxHeight = 40.0f;
            float scale = maxWidth / head.width;
            if (head.height * scale > maxHeight)
                scale = maxHeight / head.height;

            const float width = head.width * scale;
            const float height = head.height * scale;
            const Rectangle source = {
                0.0f, 0.0f, static_cast<float>(head.width),
                static_cast<float>(head.height)
            };
            const Rectangle destination = {
                avatarCenterX - width / 2.0f, centerY - height / 2.0f,
                width, height
            };

            DrawTexturePro(head, source, destination,
                { 0.0f, 0.0f }, 0.0f, WHITE);
        }
        else
        {
            const char initial[2] = {
                (member.name != nullptr && member.name[0] != '\0')
                    ? member.name[0] : '?',
                '\0'
            };
            DrawHudTextCentered(initial,
                static_cast<int>(avatarCenterX),
                static_cast<int>(centerY - 10), 20, Theme::Paper, true);
        }

        const bool fallen = (member.hp <= 0);
        const Color nameColor = fallen
            ? Fade(Theme::Red, 0.85f) : Theme::Paper;

        DrawHudText(member.name != nullptr ? member.name : "?",
            static_cast<int>(nameX), static_cast<int>(centerY - 22), 20,
            nameColor);

        const Rectangle bar = {
            nameX, centerY + 4.0f, barWidth, 8.0f
        };

        DrawRectangleRec(bar, Fade(Theme::Gold, 0.25f));

        float ratio = 0.0f;
        if (member.maxHp > 0)
            ratio = static_cast<float>(member.hp) / member.maxHp;

        if (ratio < 0.0f) ratio = 0.0f;
        if (ratio > 1.0f) ratio = 1.0f;

        if (ratio > 0.0f)
        {
            const Color fill = (ratio <= 0.30f)
                ? Theme::Red : Theme::Forest;

            DrawRectangleRec(
                { bar.x, bar.y, bar.width * ratio, bar.height }, fill);
        }

        DrawRectangleLinesEx(bar, 1.0f, Fade(Theme::Paper, 0.25f));

        DrawHudText(TextFormat("%d/%d", member.hp, member.maxHp),
            static_cast<int>(nameX + barWidth + 8.0f),
            static_cast<int>(centerY - 4.0f), 14,
            Fade(Theme::Paper, 0.82f));

        DrawRectangle(static_cast<int>(avatarCenterX - 16.0f),
            static_cast<int>(centerY + 28.0f),
            static_cast<int>(nameX + barWidth + 58.0f -
                (avatarCenterX - 16.0f)), 1,
            Fade(Theme::Paper, 0.48f));
    }
}

void UI::DrawItemNotification(const char* itemName, float timer) const
{
    if (timer <= 0.0f || itemName == nullptr || itemName[0] == '\0')
        return;

    const int width = GetScreenWidth();
    const int boxWidth = 420;
    const int boxHeight = 74;
    int x = width - boxWidth - 24;

    if (x < 24)
        x = 24;

    const int y = 104;
    float alpha = (timer < 0.35f) ? timer / 0.35f : 1.0f;
    if (alpha < 0.0f) alpha = 0.0f;

    DrawRectangle(x + 5, y + 5, boxWidth, boxHeight,
        Fade(BLACK, 0.24f * alpha));
    DrawRectangle(x, y, boxWidth, boxHeight,
        Fade(BLACK, 0.46f * alpha));
    DrawRectangleLinesEx(
        { (float)x, (float)y, (float)boxWidth, (float)boxHeight },
        2.0f, Fade(WHITE, 0.88f * alpha));

    UiDrawText("ITEM ACQUIRED", x + 24, y + 13, 14,
        Fade(Theme::Paper, 0.62f * alpha), true);
    UiDrawText(itemName, x + 24, y + 33, 26,
        Fade(Theme::Paper, alpha), true);
}

void UI::DrawAttackIndicator(const Ball& ball,
    const std::vector<Enemy>& enemies, const GameMap& map) const
{
    const AttackPlan plan = MakeAttackPlan(ball, enemies, map);
    constexpr int cell = Ball::cellSize;

    if (plan.reach <= 0) return;

    for (int d = 1; d <= plan.reach; d++)
    {
        const int cellX = ball.GetGridX() + ball.GetFacingX() * d;
        const int cellY = ball.GetGridY() + ball.GetFacingY() * d;

        DrawRectangleLines(cellX * cell, cellY * cell, cell, cell, Fade(Theme::Ink, 0.18f));
    }

    for (int d = 1; d <= plan.dashCells; d++)
    {
        const int cellX = ball.GetGridX() + ball.GetFacingX() * d;
        const int cellY = ball.GetGridY() + ball.GetFacingY() * d;

        DrawRectangle(cellX * cell, cellY * cell, cell, cell, Fade(Theme::Gold, 0.14f));
    }

    const int px = plan.targetX * cell;
    const int py = plan.targetY * cell;
    const Rectangle targetRect = {
        static_cast<float>(px),
        static_cast<float>(py),
        static_cast<float>(cell),
        static_cast<float>(cell)
    };

    DrawRectangleRec(targetRect, Fade(Theme::Gold, 0.18f));
    DrawRectangleLinesEx(targetRect, 2.0f, Theme::Ink);

    if (plan.willHit)
    {
        DrawLine(px + 10, py + 10, px + cell - 10, py + cell - 10, Theme::Burgundy);
        DrawLine(px + cell - 10, py + 10, px + 10, py + cell - 10, Theme::Burgundy);
    }
}

void UI::DrawSlash() const
{
    if (slashTimer <= 0.0f) return;

    const float progress = 1.0f - slashTimer / slashDuration;
    const float alpha = slashTimer / slashDuration;
    constexpr int cell = Ball::cellSize;

    const float cx = slashCellX * cell + cell / 2.0f;
    const float cy = slashCellY * cell + cell / 2.0f;
    const float offset = (progress - 0.5f) * 12.0f;

    const Vector2 from1 = { cx - 20.0f, cy - 20.0f + offset };
    const Vector2 to1 = { cx + 20.0f, cy + 20.0f + offset };
    const Vector2 from2 = { cx - 14.0f, cy - 24.0f + offset };
    const Vector2 to2 = { cx + 24.0f, cy + 14.0f + offset };

    DrawLineEx(from1, to1, 6.0f, Fade(Theme::Ink, alpha));
    DrawLineEx(from2, to2, 2.0f, Fade(Theme::Gold, alpha));
}



