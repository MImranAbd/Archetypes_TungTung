#pragma once

#include <string>

enum class EquipSlot
{
    Weapon,
    Armor,
    Accessory
};

enum class EquipmentId
{
    None = -1,
    IronSword = 0,
    OakStaff,
    HunterBow,
    LeatherArmor,
    Chainmail,
    Robe,
    PowerRing,
    WardRing,
    VitalityCharm,
    FlameBlade,
    FrostSpear,
    AssassinDagger,
    WarMaul,
    FlameCloak,
    FrostMail,
    ShadowGarb,
    SacredVestment,
    SwiftBoots,
    AssassinsMark,
    HuntersEye,
    Count
};

struct EquipmentDef
{
    const char* name;
    EquipSlot slot;
    int hp;
    int attack;
    int defense;
    int accuracy;
    int crit;
    int evasion;
    int resistPhysical;
    int resistFire;
    int resistIce;
    int resistWind;
    int resistLight;
    int resistDark;
};

const EquipmentDef& GetEquipment(EquipmentId id);
const char* EquipSlotName(EquipSlot slot);
const EquipmentId* AllEquipmentIds();
int AllEquipmentCount();
std::string EquipmentBonusText(const EquipmentDef& def);
