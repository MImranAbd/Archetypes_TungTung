#include "equipment.h"

namespace
{
    const EquipmentDef EquipmentTable[] = {
        { "Iron Sword", EquipSlot::Weapon, 0, 2, 0, 0, 0, 0, 0, 0, 0, 0, 0 },
        { "Oak Staff", EquipSlot::Weapon, 0, 1, 1, 0, 0, 0, 0, 0, 0, 0, 0 },
        { "Hunter Bow", EquipSlot::Weapon, 3, 1, 0, 5, 0, 0, 0, 0, 0, 0, 0 },
        { "Leather Armor", EquipSlot::Armor, 5, 0, 2, 0, 0, 0, 0, 0, 0, 0, 0 },
        { "Chainmail", EquipSlot::Armor, 8, 0, 3, 0, 0, 0, 10, 0, 0, 0, 0 },
        { "Robe", EquipSlot::Armor, 4, 1, 1, 0, 0, 0, 0, 0, 0, 0, 0 },
        { "Power Ring", EquipSlot::Accessory, 0, 2, 0, 0, 0, 0, 0, 0, 0, 0, 0 },
        { "Ward Ring", EquipSlot::Accessory, 0, 0, 2, 0, 0, 0, 0, 0, 0, 0, 0 },
        { "Vitality Charm", EquipSlot::Accessory, 10, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0 },
        { "Flame Blade", EquipSlot::Weapon, 0, 6, 0, -5, 0, 0, 0, 15, 0, 0, 0 },
        { "Frost Spear", EquipSlot::Weapon, 0, 4, 1, 5, 0, 0, 0, 0, 15, 0, 0 },
        { "Assassin Dagger", EquipSlot::Weapon, 0, 2, 0, 5, 15, 5, 0, 0, 0, 0, 0 },
        { "War Maul", EquipSlot::Weapon, 0, 9, 0, -10, 0, 0, 0, 0, 0, 0, 0 },
        { "Flame Cloak", EquipSlot::Armor, 4, 0, 2, 0, 0, 0, 0, 40, 0, 0, 0 },
        { "Frost Mail", EquipSlot::Armor, 6, 0, 3, 0, 0, 0, 0, 0, 40, 0, 0 },
        { "Shadow Garb", EquipSlot::Armor, 3, 0, 1, 0, 0, 10, 0, 0, 0, 0, 30 },
        { "Sacred Vestment", EquipSlot::Armor, 5, 0, 2, 0, 0, 0, 0, 0, 0, 40, 0 },
        { "Swift Boots", EquipSlot::Accessory, 0, 0, 0, 5, 0, 10, 0, 0, 0, 0, 0 },
        { "Assassin's Mark", EquipSlot::Accessory, 0, 1, 0, 0, 20, 0, 0, 0, 0, 0, 0 },
        { "Hunter's Eye", EquipSlot::Accessory, 0, 0, 0, 15, 5, 0, 0, 0, 0, 0, 0 }
    };

    const EquipmentId AllIds[] = {
        EquipmentId::IronSword,
        EquipmentId::OakStaff,
        EquipmentId::HunterBow,
        EquipmentId::LeatherArmor,
        EquipmentId::Chainmail,
        EquipmentId::Robe,
        EquipmentId::PowerRing,
        EquipmentId::WardRing,
        EquipmentId::VitalityCharm,
        EquipmentId::FlameBlade,
        EquipmentId::FrostSpear,
        EquipmentId::AssassinDagger,
        EquipmentId::WarMaul,
        EquipmentId::FlameCloak,
        EquipmentId::FrostMail,
        EquipmentId::ShadowGarb,
        EquipmentId::SacredVestment,
        EquipmentId::SwiftBoots,
        EquipmentId::AssassinsMark,
        EquipmentId::HuntersEye
    };

    const EquipmentDef EmptyEquipment = {
        "NONE", EquipSlot::Weapon, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0
    };

    void AppendBonus(std::string& text, const char* label, int value,
        bool percent = false)
    {
        if (value == 0) return;
        if (!text.empty()) text += "  ";

        text += label;

        if (value > 0) text += "+";
        text += std::to_string(value);

        if (percent) text += "%";
    }
}

const EquipmentDef& GetEquipment(EquipmentId id)
{
    if (id == EquipmentId::None || id == EquipmentId::Count)
        return EmptyEquipment;

    return EquipmentTable[static_cast<int>(id)];
}

const char* EquipSlotName(EquipSlot slot)
{
    switch (slot)
    {
        case EquipSlot::Weapon:    return "WEAPON";
        case EquipSlot::Armor:     return "ARMOR";
        case EquipSlot::Accessory: return "ACCESSORY";
    }

    return "SLOT";
}

const EquipmentId* AllEquipmentIds()
{
    return AllIds;
}

int AllEquipmentCount()
{
    return static_cast<int>(sizeof(AllIds) / sizeof(AllIds[0]));
}

std::string EquipmentBonusText(const EquipmentDef& def)
{
    std::string text;

    AppendBonus(text, "HP", def.hp);
    AppendBonus(text, "ATK", def.attack);
    AppendBonus(text, "DEF", def.defense);
    AppendBonus(text, "ACC", def.accuracy, true);
    AppendBonus(text, "CRIT", def.crit, true);
    AppendBonus(text, "EVA", def.evasion, true);
    AppendBonus(text, "PHY", def.resistPhysical, true);
    AppendBonus(text, "FIRE", def.resistFire, true);
    AppendBonus(text, "ICE", def.resistIce, true);
    AppendBonus(text, "WIND", def.resistWind, true);
    AppendBonus(text, "LIGHT", def.resistLight, true);
    AppendBonus(text, "DARK", def.resistDark, true);

    return text;
}

