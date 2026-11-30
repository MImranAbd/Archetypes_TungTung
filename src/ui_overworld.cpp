#include "ui.h"
#include "ui_internal.h"
#include "theme.h"
#include <raylib.h>

using namespace UiInternal;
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
    DrawBackdrop();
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

    DrawRectangle(0, 0, width, 78, Fade(Theme::Parchment, 0.96f));
    DrawRectangle(0, 77, width, 1, Fade(Theme::Ink, 0.4f));

    DrawRectangle(0, height - 60, width, 60, Fade(Theme::Parchment, 0.96f));
    DrawRectangle(0, height - 60, width, 1, Fade(Theme::Ink, 0.4f));

    const char* floorText = TextFormat("DUNGEON FLOOR %d", dungeonFloor);
    DrawCentered(floorText, width / 2, 30, 20, Theme::Muted);

    UiDrawText(TextFormat("PARTY  %d / %d", party.GetTotalHp(), party.GetTotalMaxHp()),
        24, 30, 20, Theme::Ink);

    const Rectangle partyBar = { 24.0f, 58.0f, 220.0f, 10.0f };
    DrawHpBar(partyBar, party.GetTotalHp(), party.GetTotalMaxHp(), Theme::Forest);

    int foeCount = 0;
    int foeHp = 0;
    int foeMaxHp = 0;

    for (const Enemy& enemy : enemies)
    {
        if (!enemy.IsActive()) continue;

        foeCount++;
        foeHp += enemy.GetHp();
        foeMaxHp += enemy.GetMaxHp();
    }

    if (foeCount > 0)
    {
        UiDrawText(TextFormat("FOES  %d  %d / %d", foeCount, foeHp, foeMaxHp),
            width - 244, 30, 20, Theme::Ink);

        const Rectangle enemyBar = { static_cast<float>(width) - 244.0f, 58.0f, 220.0f, 10.0f };
        DrawHpBar(enemyBar, foeHp, foeMaxHp, Theme::Burgundy);
    }
    else
    {
        UiDrawText("CLEARED", width - 244, 30, 20, Theme::Muted);
    }

    UiDrawText("WASD  MOVE     SHIFT  RUN     SPACE  SLASH     J  OPEN     P / TAB  MENU     I  ITEMS",
        24, height - 42, 18, Theme::Muted);

    const int reach = ball.IsRunning() ? 3 : (ball.IsMoving() ? 2 : 1);
    const char* reachText = TextFormat("REACH  %d", reach);
    UiDrawText(reachText, width - UiMeasureText(reachText, 18) - 24, height - 42, 18, Theme::Muted);
}

void UI::DrawItemNotification(const char* itemName, float timer) const
{
    if (timer <= 0.0f || itemName == nullptr || itemName[0] == '\0')
        return;

    const int width = GetScreenWidth();
    const int boxWidth = 420;
    const int boxHeight = 74;
    int x = width / 2 + 170;

    if (x + boxWidth > width - 24)
        x = width - boxWidth - 24;

    const int y = 104;
    float alpha = (timer < 0.35f) ? timer / 0.35f : 1.0f;
    if (alpha < 0.0f) alpha = 0.0f;

    DrawRectangle(x + 5, y + 5, boxWidth, boxHeight,
        Fade(Theme::Ink, 0.18f * alpha));
    DrawRectangle(x, y, boxWidth, boxHeight,
        Fade(Theme::Parchment, 0.97f * alpha));
    DrawRectangle(x, y, 7, boxHeight, Fade(Theme::Gold, alpha));
    DrawRectangleLinesEx(
        { (float)x, (float)y, (float)boxWidth, (float)boxHeight },
        2.0f, Fade(Theme::Ink, 0.55f * alpha));

    UiDrawText("ITEM ACQUIRED", x + 24, y + 13, 14,
        Fade(Theme::Muted, alpha), true);
    UiDrawText(itemName, x + 24, y + 33, 26,
        Fade(Theme::Ink, alpha), true);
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


