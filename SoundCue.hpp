#pragma once
#include <cstddef>
// Semantic events, independent of Allegro and rendering.
enum class SoundCue : std::size_t {
    ZombieDeath,ShopBuy,BuildWall,BuildTower,Machinegun,Sniper,Shotgun,
    Beam,MultiShot,Pierce,Explosion,Ricochet,Ring,Wave,Burn,
    Pulse,Mortar,Lightning,CardDraw,HordeWarning,Count
};
