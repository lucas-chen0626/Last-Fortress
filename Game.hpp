#pragma once
#include "Camera.hpp"
#include "BuildingVisual.hpp"
#include "Units.hpp"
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
    Game();
    ~Game();
    void run();
private:
    void handle(const ALLEGRO_EVENT& event);
    void tick();
    void paint();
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
    bool showSprites=true;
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
