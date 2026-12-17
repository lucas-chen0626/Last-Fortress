#pragma once
#include "Units.hpp"
#include <optional>
#include <limits>
#include <random>
#include <set>
#include <string>
#include <vector>

struct SpawnArea {
    Vec2 center;
    double width,height;
};

namespace spawnConfig {
// [平衡] 生成區｜預設寬、高（格）。下表按北方起順時針排列，座標是矩形中心。
constexpr double width=16,height=16;
struct Zone { const char* name; SpawnArea area; };
inline constexpr Zone zones[]={
    {"n", {{48,9},width,height}}, {"ne",{{87,9},width,height}},
    {"e", {{87,48},width,height}}, {"se",{{87,87},width,height}},
    {"s", {{48,87},width,height}}, {"sw",{{9,87},width,height}},
    {"w", {{9,48},width,height}}, {"nw",{{9,9},width,height}}
};
// [平衡] 生成限制｜連續全失敗批數、指令預設間隔（秒）、每隻嘗試次數與單次指令上限。正式波次間隔另見 Survival.hpp。
constexpr int maxEmptyBatches=20;
constexpr double defaultInterval=.1;
constexpr int attemptsPerUnit=32, maxCheatCount=5000;
// Largest first so smaller bodies can fill remaining gaps.
struct Kind { const char* name; UnitType type; };
inline constexpr Kind kinds[]={
    {"boss",UnitType::BossZombie}, {"heavy",UnitType::HeavyZombie},
    {"fast",UnitType::FastZombie}, {"normal",UnitType::NormalZombie}
};
using Mix=std::array<int,std::size(kinds)>; // Boss, Heavy, Fast, Normal
// [平衡] 混編｜Boss、Heavy、Fast、Normal 相對權重。會影響 mixed 指令及所有沿用 defaultMix 的一般生成與波次。
inline constexpr Mix defaultMix{1,14,25,60};
}

struct SpawnRequest {
    std::optional<UnitType> type; // Empty means mixed.
    int count=0;
    std::vector<SpawnArea> areas;
    int batch=0; // Zero keeps the original one-shot behavior.
    double interval=spawnConfig::defaultInterval;
    spawnConfig::Mix mix=spawnConfig::defaultMix;
};
struct SpawnResult {
    int spawned=0;
    bool siege=false;
    std::vector<int> perArea;
};
std::optional<SpawnRequest> parseSpawn(std::string text,std::optional<Vec2> mouse);

class Spawner {
public:
    Spawner(const Map& map,Units& units,unsigned seed=std::random_device{}())
        : world(map),army(units),rng(seed) {}
    SpawnResult spawn(const SpawnRequest& request);
    int spawn(UnitType type,int count,SpawnArea area) {
        return spawn({type,count,{area}}).spawned;
    }
private:
    const Map& world;
    Units& army;
    std::mt19937 rng;
    void place(UnitType type,int count,SpawnArea area,std::set<UnitId>& ids);
};

struct SpawnProgress {
    int total,remaining;
    bool missingTarget=false, stopped=false;
};

class SpawnScheduler {
public:
    explicit SpawnScheduler(Spawner& source) : spawner(source) {}
    SpawnProgress start(SpawnRequest request,int slots=std::numeric_limits<int>::max());
    // Advance only by simulated time. Return results for finished jobs.
    std::vector<SpawnProgress> update(double seconds,int slots=std::numeric_limits<int>::max());
    void clear() { jobs.clear(); generated=0; }
    int spawned() const { return generated; }
    size_t active() const { return jobs.size(); }
    int pending() const;
private:
    struct Job {
        SpawnRequest request;
        SpawnProgress progress;
        double elapsed=0;
        int emptyBatches=0;
        bool firstDue=false;
    };
    Spawner& spawner;
    std::vector<Job> jobs;
    int generated=0;
    void generate(Job& job,int& slots);
};
