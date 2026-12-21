#pragma once
#include "Camera.hpp"
#include "BuildKeys.hpp"
#include "BuildingVisual.hpp"
#include "FieldVisual.hpp"
#include "CardVisual.hpp"
#include "HudVisual.hpp"
#include "MenuArt.hpp"
#include "GameAudio.hpp"
#include "MountainVisual.hpp"
#include "Units.hpp"
#include "Survival.hpp"
#include <set>
#include "BuildingManager.hpp"
#include <allegro5/allegro_font.h>
#include <allegro5/allegro.h>
#include <array>
#include <memory>
#include <optional>
#include <string>

class Game {
public:
    enum class Mode { Survival, Sandbox };
    explicit Game(Mode mode=Mode::Survival,bool showTitle=true);
    std::optional<Mode> restart() const { return nextMode; }
    const Survival& survival() const { return match; }
    Economy& economy() { return units.economy; }
    const Economy& economy() const { return units.economy; }
    bool setKillReward(UnitId id,int amount) { return units.setKillReward(id,amount); }
    ~Game();
    void run();
private:
    void handle(const ALLEGRO_EVENT& event);
    void consoleKey(int key);
    void tick();
    int toolAt(Vec2 p) const;
    void paint();
    void cancelBuild();
    bool buildKey(int key);
    BuildingType buildType() const;
    bool placeBuilding(BuildingType type,Cell cell);
    int buildMenu=0; // Build prefix or demolition key, 0 when closed.
    bool woodTool=false,wallStroke=false;
    const buildKeys::Choice* quickBuild=nullptr;
    void render();
    std::vector<RenderItem> renderItems;
    int gatherItems();
    void drawObjects() const;
    void drawBuildingInfo(const Building&) const;
    Team team=Team::Blue;
    bool spawnWander=false;
    bool attackClick=false;
    std::string commandError;
    const Route* debugRoute() const;
    TargetId enemyAt(Vec2 point) const;
    bool showFlow=false;
    UnitType debugType=UnitType::baseunit2;
    void drawFlow() const;
    void drawUnitInfo() const;
    void finishSelection();
    bool shiftDown() const { return keys[ALLEGRO_KEY_LSHIFT] || keys[ALLEGRO_KEY_RSHIFT]; }
    void drawUnitDebug() const;
    void drawTools() const;
    void releaseInput();
    void syncViewport();
    void toggleFullscreen();
    Map map;
    BuildingManager buildings{map};
    Units units{map,buildings};
    Spawner spawner{map,units};
    SpawnScheduler spawnJobs{spawner};
    Survival match{spawner,units};
    Mode gameMode;
    bool titleOpen=false;
    int lastWarningWave=0;
    std::optional<MenuScreen> menuScreen() const;
    void menuAction(MenuAction action);
    std::optional<Mode> nextMode;
    void drawClock() const;
    void drawCardMenu() const;
    void drawShop() const;
    void drawShopButton() const;
    bool shopButtonAt(Vec2 point) const;
    void toggleShop();
    void shopClick(Vec2 point);
    bool shopOpen=false,shopWasPaused=false;
    shopConfig::Category shopCategory=shopConfig::Category::Towers;
    std::string shopMessage;
    void drawCardCheatButton() const;
    bool cardCheatAt(Vec2 point) const;
    void openCardCheat();
    bool cardResumePaused=false;
    void chooseCard(std::size_t index);
    int cardAt(Vec2 point) const;
    void reportSpawn(SpawnProgress progress);
    bool typing=false;
    std::string input,spawnMessage;
    double messageUntil=0;
    std::set<UnitId> selectedUnits;
    std::optional<Vec2> selectionStart;
    bool showAttacks=true, showBodies=true, showRadii=false, showGoals=true;
    bool addSelection=false, showAttackRange=false, showDetails=true;
    Camera camera;
    std::unique_ptr<ALLEGRO_DISPLAY, decltype(&al_destroy_display)> display{nullptr, al_destroy_display};
    std::unique_ptr<ALLEGRO_TIMER, decltype(&al_destroy_timer)> timer{nullptr, al_destroy_timer};
    std::unique_ptr<ALLEGRO_EVENT_QUEUE, decltype(&al_destroy_event_queue)> queue{nullptr, al_destroy_event_queue};
    std::unique_ptr<ALLEGRO_FONT, decltype(&al_destroy_font)> font{nullptr, al_destroy_font};
    BuildingVisual art;
    FieldVisual fieldArtView;
    CardVisual cardArt;
    HudVisual hudArt;
    MenuArt menuArt;
    GameAudio audio;
    MountainVisual mountains;
    bool showSprites=true, showBars=true;
    static constexpr int selectTool = 6;
    static constexpr int terrainTool = selectTool + 1;
    int tool = selectTool;
    BuildingId selected = 0;
    bool showNames = true, showOccupancy = true, rejected = false;
    int fps = 0, frameCount = 0;
    double sampleStart = 0;
    std::array<bool, ALLEGRO_KEY_MAX> keys{};
    Vec2 mouse{};
    std::optional<Terrain> brush;
    std::optional<Cell> lastCell;
    bool dragging = false;
    bool running = true, focused = true, inside = false, grid = true, overlay = true;
    std::string title;
#ifdef _WIN32
    std::unique_ptr<class GameKeyboard> keyboard;
#endif
};
