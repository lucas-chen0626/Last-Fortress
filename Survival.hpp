#pragma once
#include "Spawner.hpp"

namespace survivalConfig {
// [平衡] 時間軸｜一般生成開始、取消剩餘波次、結算（開局起算秒數）。準備期長度還要同步調整下方第一波。
constexpr int regularStart=30, waveStop=240, end=270; // Simulation seconds.
// [平衡] 存活上限｜紅方殭屍達上限時暫緩自動生成，手動指令仍可超額。
constexpr int maxAlive=1200;
constexpr int respawnSeconds=10, respawnRings=8;
// [平衡] 一般生成｜起始速率（隻／秒）、每分鐘增加的速率（隻／秒）。從 regularStart 連續線性成長。
constexpr double initialRate=1, ratePerMinute=.5;
constexpr Cell base{46,46};
constexpr Vec2 player{48.5,52};
// [平衡] 一般兵種｜可用獨立權重取代 defaultMix。順序固定為 Boss、Heavy、Fast、Normal。
constexpr spawnConfig::Mix regularMix=spawnConfig::defaultMix;
struct Wave {
    int at,count,directions,batch;
    double interval;
    spawnConfig::Mix mix; // Boss, Heavy, Fast, Normal
};
// [平衡] 波次｜開局秒數、總隻數、方向數、每批合計隻數、間隔（秒）、混編權重。按時間升冪排列。
// 單波可將最後一欄改成 {5,25,30,40}，其他波不受影響。
inline constexpr Wave waves[]={
    { 30,200,1,8,.1,spawnConfig::defaultMix},
    { 90,400,2,8,.1,spawnConfig::defaultMix},
    {150,600,3,8,.1,spawnConfig::defaultMix},
    {210,800,4,8,.1,spawnConfig::defaultMix}
};
static_assert(regularStart<waveStop && waveStop<end && maxAlive>0);
}

class Survival {
public:
    Survival(Spawner& spawner,Units& units,unsigned seed=std::random_device{}())
        : source(spawner),army(units),waveJobs(spawner),rng(seed) {}
    // Called after loading the map and its strategic targets.
    void start();
    bool tick(); // True only on the transition to settlement.
    void pause(bool value) { if(!settled()) paused_=value; }
    bool paused() const { return paused_; }
    enum class Result { Running, Victory, Defeat };
    Result result() const { return outcome; }
    bool settled() const { return outcome!=Result::Running; }
    bool playerAlive() const { return army.player(Team::Blue)!=nullptr; }
    double respawnRemaining() const { return std::max(0,respawnAt-ticks)/config::hz; }
    double elapsed() const { return ticks/config::hz; }
    double remaining() const { return survivalConfig::end-elapsed(); }
    int currentWave() const { return wave; }
    std::optional<int> nextWaveTime() const;
    const std::vector<int>& nextDirections() const { return directions; } // Indices in spawnConfig::zones.
    int alive() const;
    double regularRate() const;
    int regularSpawned() const { return regularCount; }
    int waveSpawned() const { return waveCount; }
    int wavePending() const { return waveJobs.pending(); }
private:
    Spawner& source;
    Units& army;
    SpawnScheduler waveJobs;
    std::mt19937 rng;
    std::vector<int> directions;
    Result outcome=Result::Running;
    int respawnAt=0;
    int ticks=0,wave=0,regularCount=0,waveCount=0;
    size_t nextZone=0;
    double credit=0;
    bool paused_=false,started=false;
    void chooseDirections();
};
