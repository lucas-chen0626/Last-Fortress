#pragma once
#include "Building.hpp"
#include <allegro5/allegro.h>

namespace buildKeys {
constexpr int menu=ALLEGRO_KEY_B, defense=ALLEGRO_KEY_V;
constexpr int demolish=ALLEGRO_KEY_F, siege=ALLEGRO_KEY_X;
constexpr int spawnMode=ALLEGRO_KEY_N;
constexpr int attackOverlay=ALLEGRO_KEY_J;
struct Choice { int prefix,key; BuildingType type; };
inline constexpr Choice choices[]={
    {menu,ALLEGRO_KEY_B,BuildingType::StoneWall},
    {menu,ALLEGRO_KEY_G,BuildingType::WoodWall},
    {menu,ALLEGRO_KEY_V,BuildingType::WoodGate},
    {menu,ALLEGRO_KEY_F,BuildingType::StoneGate},
    {defense,ALLEGRO_KEY_A,BuildingType::MachineGunTower},
    {defense,ALLEGRO_KEY_C,BuildingType::CannonTower},
    {defense,ALLEGRO_KEY_R,BuildingType::PiercingTower},
    {defense,ALLEGRO_KEY_S,BuildingType::FlameTower},
    {defense,ALLEGRO_KEY_E,BuildingType::ElectricTrap}
};
}
