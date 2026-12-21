#include "Game.hpp"
#include "GameKeyboard.hpp"
#include <allegro5/allegro_primitives.h>
#include <algorithm>
#include <cmath>
#include <iomanip>
#include <iostream>
#include <sstream>
#include <stdexcept>

namespace {
constexpr int gridKey = ALLEGRO_KEY_G, overlayKey = ALLEGRO_KEY_O, exportKey = ALLEGRO_KEY_E;
constexpr unsigned blockButton = 1, clearButton = 2, panButton = 3;
constexpr int panelX = 8, panelY = 8, buttonW = 84, buttonH = 24;

using B=BuildingType;
using U=UnitType;
struct Tool {
    const char* label;
    B building=B::Count;
    U unit=U::Count;
};
constexpr Tool tools[]={
    {"StoneWall",B::StoneWall},{"2x2",B::Size2},{"3x3",B::Size3},
    {"4x4",B::Size4},{"StoneGate",B::StoneGate},{"Elec Trap",B::ElectricTrap},
    {"Select"},{"Terrain"},{"baseunit1",B::Count,U::baseunit1},
    {"baseunit2",B::Count,U::baseunit2},{"baseunit3",B::Count,U::baseunit3},{"Player",B::Count,U::Player},
    {"Base",B::Base},{"Turret",B::Turret},{"Horde"},
    {"Normal",B::Count,U::NormalZombie},{"Fast",B::Count,U::FastZombie},{"Heavy",B::Count,U::HeavyZombie},
    {"Boss",B::Count,U::BossZombie},{"MG Tower",B::MachineGunTower},{"Cannon",B::CannonTower},
    {"Flame",B::FlameTower},{"Piercing",B::PiercingTower}
};
constexpr int modeButton=14, toolCount=static_cast<int>(std::size(tools));
constexpr int sandboxHelpY=panelY+(toolCount+2)/3*buttonH;

const char* buildingName(BuildingType t) {
    if(t==B::WoodWall) return "WoodWall";
    if(t==B::WoodGate) return "WoodGate";
    for(const auto& entry:tools) if(entry.building==t) return entry.label;
    return "?";
}
ALLEGRO_COLOR factionColor(Team t) {
    return t==Team::Blue ? al_map_rgb(51,115,205) : al_map_rgb(194,70,63);
}
void healthBar(float x,float y,float width,double fraction,Team t) {
    al_draw_filled_rectangle(x,y,x+width,y+4,al_map_rgb(40,35,34));
    al_draw_filled_rectangle(x,y,x+width*float(fraction),y+4,factionColor(t));
}
int sandboxToolAt(Vec2 p) {
    if (p.x < panelX || p.y < panelY) return -1;
    int col = int(p.x-panelX)/buttonW, row = int(p.y-panelY)/buttonH;
    int index = row*3+col;
    return col<3 && index<toolCount ? index : -1;
}
void drawDamageArea(const Camera& camera,const AttackArea& area) {
    Vec2 p=camera.toScreen(area.origin);
    double scale=camera.pixelsPerTile();
    float ratio=float(camera.groundRatio());
    const auto& shape=area.shape;
    const auto color=al_map_rgb(255,156,38);
    float x=float(p.x), y=float(p.y), r=float(shape.radius*scale);
    if(shape.kind==AttackShape::Circle) {
        al_draw_ellipse(x,y,r,r*ratio,color,2);
    } else if(shape.kind==AttackShape::Sector) {
        double a=std::atan2(area.facing.y,area.facing.x), h=area.halfAngle();
        al_draw_elliptical_arc(x,y,r,r*ratio,float(a-h),float(2*h),color,2);
        for(double edge:{a-h,a+h})
            al_draw_line(x,y,x+r*float(std::cos(edge)),y+r*ratio*float(std::sin(edge)),color,2);
    } else if(shape.kind==AttackShape::Line) {
        auto point=[&](double along,double across) {
            return Vec2{p.x+scale*(along*area.facing.x-across*area.facing.y),
                        p.y+scale*ratio*(along*area.facing.y+across*area.facing.x)};
        };
        double h=shape.width*.5;
        Vec2 corners[]={point(0,-h),point(shape.length,-h),point(shape.length,h),point(0,h)};
        for(int i=0;i<4;++i) {
            Vec2 a=corners[i], b=corners[(i+1)%4];
            al_draw_line(float(a.x),float(a.y),float(b.x),float(b.y),color,2);
        }
    }
}
void outline(Vec2 a, Vec2 b, ALLEGRO_COLOR color, bool dashed) {
    if (!dashed) {
        al_draw_rectangle(float(a.x),float(a.y),float(b.x),float(b.y),color,2);
        return;
    }
    for (double x=a.x; x<b.x; x+=12) {
        float end=float(std::min(x+7,b.x));
        al_draw_line(float(x),float(a.y),end,float(a.y),color,2);
        al_draw_line(float(x),float(b.y),end,float(b.y),color,2);
    }
    for (double y=a.y; y<b.y; y+=12) {
        float end=float(std::min(y+7,b.y));
        al_draw_line(float(a.x),float(y),float(a.x),end,color,2);
        al_draw_line(float(b.x),float(y),float(b.x),end,color,2);
    }
}
void fill(Vec2 a, Vec2 b, ALLEGRO_COLOR color) {
    al_draw_filled_rectangle(float(a.x),float(a.y),float(b.x),float(b.y),color);
}
}

int Game::toolAt(Vec2 p) const {
    return gameMode==Mode::Sandbox ? sandboxToolAt(p) : -1;
}

Game::Game(Mode initialMode,bool showTitle) : gameMode(initialMode), titleOpen(initialMode==Mode::Survival && showTitle), camera({config::width,config::height},{double(map.width()),double(map.height())}) {
    al_set_new_display_flags(ALLEGRO_FULLSCREEN_WINDOW);
    display.reset(al_create_display(config::width,config::height));
    if(!display) {
        al_set_new_display_flags(ALLEGRO_WINDOWED);
        display.reset(al_create_display(config::width,config::height));
    }
    if (!display) throw std::runtime_error("Cannot create Allegro display");
    syncViewport();
    art.load();
    fieldArtView.load();
    mountains.load();
    cardArt.load();
    hudArt.load();
    menuArt.load();
    audio.load();
    font.reset(al_create_builtin_font());
    if (!font) throw std::runtime_error("Cannot create toolbar font");
    sampleStart = al_get_time();
    timer.reset(al_create_timer(1.0/config::hz));
    if (!timer) throw std::runtime_error("Cannot create Allegro timer");
    queue.reset(al_create_event_queue());
    if (!queue) throw std::runtime_error("Cannot create Allegro event queue");
    al_register_event_source(queue.get(),al_get_display_event_source(display.get()));
    al_register_event_source(queue.get(),al_get_keyboard_event_source());
    al_register_event_source(queue.get(),al_get_mouse_event_source());
    al_register_event_source(queue.get(),al_get_timer_event_source(timer.get()));
#ifdef _WIN32
    keyboard=std::make_unique<GameKeyboard>();
    keyboard->attach(display.get(),queue.get());
#endif
}

Game::~Game() = default;

void Game::run() {
    spawnJobs.clear();
    if(gameMode==Mode::Survival) {
        if(!units.place(B::Base,survivalConfig::base)) throw std::runtime_error("Cannot place starting Base");
        auto player=units.spawn(U::Player,survivalConfig::player);
        if(!player) throw std::runtime_error("Cannot place starting Player");
        selectedUnits.insert(player);
        auto center=camera.toScreen({map.width()*.5,map.height()*.5});
        camera.drag({center.x-camera.viewportSize().x*.5,center.y-camera.viewportSize().y*.5});
        showNames=showOccupancy=grid=false;
        match.start();
        if(!titleOpen) audio.startMusic();
    }
    render();
    al_start_timer(timer.get());
    while (running) {
        ALLEGRO_EVENT event;
        al_wait_for_event(queue.get(), &event);
#ifdef _WIN32
        if(keyboard->translate(event)) handle(event);
#else
        handle(event);
#endif
        if (running && al_is_event_queue_empty(queue.get())) render();
    }
    al_stop_timer(timer.get());
}

void Game::syncViewport() {
    camera.resize({double(al_get_display_width(display.get())),double(al_get_display_height(display.get()))});
    cancelBuild();
    // A drag or brush started in the old coordinate system cannot continue safely.
    selectionStart.reset();
    dragging=false;
    brush.reset();
    lastCell.reset();
    ALLEGRO_MOUSE_STATE state{};
    al_get_mouse_state(&state);
    mouse={double(state.x),double(state.y)};
    inside=state.display==display.get() && mouse.x>=0 && mouse.y>=0 &&
           mouse.x<camera.viewportSize().x && mouse.y<camera.viewportSize().y;
}

void Game::toggleFullscreen() {
    auto d=display.get();
    bool fullscreen=(al_get_display_flags(d)&ALLEGRO_FULLSCREEN_WINDOW)!=0;
    if(!al_set_display_flag(d,ALLEGRO_FULLSCREEN_WINDOW,!fullscreen)) {
        std::cerr<<"Could not switch display mode\n";
        return;
    }
    if(fullscreen && (al_get_display_width(d)!=config::width || al_get_display_height(d)!=config::height))
        al_resize_display(d,config::width,config::height);
    syncViewport();
}

void Game::cancelBuild() {
    buildMenu=0;
    quickBuild=nullptr;
    wallStroke=false;
    lastCell.reset();
}

B Game::buildType() const {
    if(quickBuild) return quickBuild->type;
    if(buildMenu) return B::Count;
    auto type=tools[tool].building;
    if(woodTool && isWall(type)) return B::WoodWall;
    if(woodTool && isGate(type)) return B::WoodGate;
    return type;
}

bool Game::placeBuilding(B type,Cell cell) {
    if(gameMode==Mode::Survival && (!quickBuild || quickBuild->type!=type || team!=Team::Blue)) return false;
    commandError.clear();
    if(!economy().canAfford(Economy::price(type))) {
        commandError="Not enough money";
        wallStroke=false;
        return false;
    }
    if(!units.place(type,cell,team)) {
        if(isGate(type) && !buildings.hasGateSupports(cell,team))
            commandError="Gate needs opposite friendly walls";
        return false;
    }
    if(isGate(type)) fieldArtView.rememberGate(map,buildings,cell,team);
    audio.play(isWall(type)||isGate(type)?SoundCue::BuildWall:SoundCue::BuildTower);
    return true;
}

bool Game::buildKey(int key) {
    if((buildMenu || quickBuild) && key==ALLEGRO_KEY_ESCAPE) {
        cancelBuild();
        rejected=false;
        return true;
    }
    if(key==ALLEGRO_KEY_TAB || (buildMenu==buildKeys::demolish &&
       (key==ALLEGRO_KEY_A || key==buildKeys::siege || key==ALLEGRO_KEY_T))) {
        cancelBuild();
        rejected=false;
    }
    bool prefix=key==buildKeys::menu || key==buildKeys::defense || key==buildKeys::demolish;
    if(dragging) return prefix;
    if(buildMenu && buildMenu!=buildKeys::demolish) {
        int pending=buildMenu;
        buildMenu=0;
        // Resolve BV and BF before interpreting V or F on their own.
        for(const auto& choice:buildKeys::choices) if(choice.prefix==pending && key==choice.key) {
            quickBuild=&choice;
            return true;
        }
    }
    if(!prefix) return false;
    cancelBuild();
    brush.reset();
    selectionStart.reset();
    attackClick=false;
    commandError.clear();
    rejected=false;
    buildMenu=key;
    return true;
}

void Game::releaseInput() {
    cancelBuild();
    attackClick=false;
    dragging = false;
    selectionStart.reset();
    keys.fill(false);
    inside = false;
    brush.reset();
    lastCell.reset();
}

void Game::reportSpawn(SpawnProgress p) {
    spawnMessage="Red Horde: "+std::to_string(p.total-p.remaining)+" / "+std::to_string(p.total)+" spawned";
    if(p.stopped) spawnMessage+=" | Stopped: no space";
    if(p.missingTarget) spawnMessage+=" | No blue target - select red and press X later";
    messageUntil=al_get_time()+8;
}

void Game::consoleKey(int key) {
    if(key==ALLEGRO_KEY_ESCAPE) { typing=false; return; }
    if(key==ALLEGRO_KEY_ENTER || key==ALLEGRO_KEY_PAD_ENTER) {
        typing=false;
        std::optional<Vec2> point;
        if(inside && toolAt(mouse)<0) {
            auto p=camera.toWorld(mouse);
            if(map.isInside(Map::worldToCell(p))) point=p;
        }
        std::istringstream words(input);
        std::string command;
        words>>command>>std::ws;
        if(command=="god" && words.eof()) {
            units.setGodMode(!units.godMode());
            spawnMessage=units.godMode()?"Blue god mode on":"Blue god mode off";
            messageUntil=al_get_time()+4;
            return;
        }
        if(command=="money") {
            if(words.eof()) {
                economy().setInfinite(!economy().infinite());
                spawnMessage=economy().infinite()?"Unlimited money on":"Unlimited money off";
            } else {
                Economy::Amount amount=0;
                std::string extra;
                if((words>>amount) && !(words>>extra) && amount>0 && economy().add(amount))
                    spawnMessage="Money +"+std::to_string(amount);
                else spawnMessage="Expected a positive amount, e.g. money 10000";
            }
            messageUntil=al_get_time()+4;
            return;
        }
        auto request=parseSpawn(input,point);
        if(request) {
            bool batched=request->batch>0;
            auto progress=spawnJobs.start(std::move(*request));
            reportSpawn(progress);
            if(batched && progress.remaining) spawnMessage="First batch | "+spawnMessage;
        } else spawnMessage="Invalid spawn. Example: spawn normal 200 N batch 8 interval 0.1";
        messageUntil=al_get_time()+8;
        return;
    }
    if(key==ALLEGRO_KEY_BACKSPACE) { if(!input.empty()) input.pop_back(); return; }
    if(input.size()>=96) return;
    if(key>=ALLEGRO_KEY_A && key<=ALLEGRO_KEY_Z) input+=char('a'+key-ALLEGRO_KEY_A);
    else if(key>=ALLEGRO_KEY_0 && key<=ALLEGRO_KEY_9) input+=char('0'+key-ALLEGRO_KEY_0);
    else if(key>=ALLEGRO_KEY_PAD_0 && key<=ALLEGRO_KEY_PAD_9) input+=char('0'+key-ALLEGRO_KEY_PAD_0);
    else if(key==ALLEGRO_KEY_SPACE) input+=' ';
    else if(key==ALLEGRO_KEY_FULLSTOP || key==ALLEGRO_KEY_PAD_DELETE) input+='.';
    else if(key==ALLEGRO_KEY_MINUS || key==ALLEGRO_KEY_PAD_MINUS) input+='-';
}

std::optional<MenuScreen> Game::menuScreen() const {
    if(titleOpen) return MenuScreen::Title;
    if(gameMode==Mode::Survival && match.settled())
        return match.result()==Survival::Result::Victory ? MenuScreen::Victory : MenuScreen::Defeat;
    return {};
}
void Game::menuAction(MenuAction action) {
    if(action==MenuAction::Exit) { running=false; return; }
    if(action!=MenuAction::Start) return;
    if(titleOpen) {
        titleOpen=false;
        releaseInput();
        audio.startMusic();
    } else {
        nextMode=Mode::Survival;
        running=false;
    }
}
void Game::handle(const ALLEGRO_EVENT& e) {
    switch (e.type) {
    case ALLEGRO_EVENT_DISPLAY_RESIZE:
        al_acknowledge_resize(display.get());
        syncViewport();
        return;
    case ALLEGRO_EVENT_DISPLAY_CLOSE: running = false; return;
    case ALLEGRO_EVENT_DISPLAY_SWITCH_OUT: typing=false; focused = false; releaseInput(); return;
    case ALLEGRO_EVENT_DISPLAY_SWITCH_IN: focused = true; return;
    case ALLEGRO_EVENT_MOUSE_LEAVE_DISPLAY:
        inside = false; selectionStart.reset(); dragging = false; wallStroke=false; brush.reset(); lastCell.reset(); return;
    }
    // Menus take exclusive input and timer events never advance gameplay here.
    if(auto screen=menuScreen()) {
        if(!focused) return;
        if(e.type==ALLEGRO_EVENT_KEY_UP) keys.at(e.keyboard.keycode)=false;
        if(e.type==ALLEGRO_EVENT_KEY_DOWN) {
            const int key=e.keyboard.keycode;
            if(keys.at(key)) return;
            keys.at(key)=true;
            if(key==ALLEGRO_KEY_F11) toggleFullscreen();
            else if(key==ALLEGRO_KEY_ESCAPE) menuAction(MenuAction::Exit);
            else if(key==ALLEGRO_KEY_ENTER || key==ALLEGRO_KEY_PAD_ENTER ||
                    key==ALLEGRO_KEY_SPACE || (key==ALLEGRO_KEY_F5 && !titleOpen)) {
                menuAction(MenuAction::Start);
                keys.at(key)=true;
            }
        }
        if(e.type==ALLEGRO_EVENT_MOUSE_AXES || e.type==ALLEGRO_EVENT_MOUSE_BUTTON_DOWN ||
           e.type==ALLEGRO_EVENT_MOUSE_BUTTON_UP) {
            mouse={double(e.mouse.x),double(e.mouse.y)};
            inside=true;
            if(e.type==ALLEGRO_EVENT_MOUSE_BUTTON_DOWN && e.mouse.button==1)
                menuAction(MenuLayout(camera.viewportSize()).actionAt(*screen,mouse));
        }
        return;
    }
    if (e.type == ALLEGRO_EVENT_TIMER) { tick(); return; }
    if (!focused) return;
    switch (e.type) {
    case ALLEGRO_EVENT_KEY_DOWN:
        if(keys.at(e.keyboard.keycode)) break;
        keys.at(e.keyboard.keycode) = true;
        // The card modal receives 1/2/3 before the normal weapon switch.
        if(units.cards.pending()) {
            const int key=e.keyboard.keycode;
            if(key>=ALLEGRO_KEY_1 && key<=ALLEGRO_KEY_3) chooseCard(key-ALLEGRO_KEY_1);
            else if(key>=ALLEGRO_KEY_PAD_1 && key<=ALLEGRO_KEY_PAD_3) chooseCard(key-ALLEGRO_KEY_PAD_1);
            else if(key==ALLEGRO_KEY_F11) toggleFullscreen();
            else if(key==ALLEGRO_KEY_F5) { nextMode=Mode::Survival; running=false; }
            return;
        }
        if(shopOpen) {
            if(e.keyboard.keycode==ALLEGRO_KEY_F8 || e.keyboard.keycode==ALLEGRO_KEY_ESCAPE) {
                toggleShop();
                keys.at(e.keyboard.keycode)=true;
            } else if(e.keyboard.keycode==ALLEGRO_KEY_F11) toggleFullscreen();
            else if(e.keyboard.keycode==ALLEGRO_KEY_F5) { nextMode=Mode::Survival; running=false; }
            return;
        }
        if(typing) { consoleKey(e.keyboard.keycode); break; }
        if(e.keyboard.keycode==ALLEGRO_KEY_F8 && gameMode==Mode::Survival) {
            toggleShop();
            keys.at(ALLEGRO_KEY_F8)=true;
            return;
        }
        if(e.keyboard.keycode==ALLEGRO_KEY_F7 && gameMode==Mode::Survival) {
            openCardCheat();
            keys.at(ALLEGRO_KEY_F7)=true; // Suppress physical key repeat.
            return;
        }
        if(gameMode==Mode::Survival) {
            switch(e.keyboard.keycode) {
            case ALLEGRO_KEY_F6: case ALLEGRO_KEY_TAB: case ALLEGRO_KEY_K:
            case buildKeys::spawnMode: return;
            }
        }
        if(e.keyboard.keycode==ALLEGRO_KEY_F5 && gameMode==Mode::Sandbox) {
            int bases=0,players=0;
            buildings.forEachAlive([&](const Building& b){
                if(b.team==Team::Blue && b.type()==B::Base) ++bases;
            });
            for(const auto& u:units.all())
                if(!u.removed && u.team==Team::Blue && u.type==U::Player) ++players;
            if(bases!=1 || players!=1) {
                spawnMessage="Survival needs exactly one Blue Base and one Blue Player";
                messageUntil=al_get_time()+5;
                return;
            }
            releaseInput();
            keys.at(ALLEGRO_KEY_F5)=true; // Ignore key repeat until the physical release.
            rejected=false;
            commandError.clear();
            team=Team::Blue;
            tool=selectTool;
            selected=0;
            selectedUnits.clear();
            if(auto player=units.player(team)) selectedUnits.insert(player->id);
            spawnJobs.clear();
            gameMode=Mode::Survival;
            showAttackRange=false;
            match.start();
            lastWarningWave=0;
            audio.startMusic();
            spawnMessage="Survival started with current map";
            messageUntil=al_get_time()+4;
            return;
        }
        if(e.keyboard.keycode==ALLEGRO_KEY_F5 || e.keyboard.keycode==ALLEGRO_KEY_F6) {
            nextMode=e.keyboard.keycode==ALLEGRO_KEY_F5 ? Mode::Survival : Mode::Sandbox;
            running=false;
            return;
        }
        if(e.keyboard.keycode==ALLEGRO_KEY_SPACE) {
            match.pause(!match.paused());
            cancelBuild();
            dragging=attackClick=false;
            brush.reset();
            selectionStart.reset();
            return;
        }
        if((match.paused() || match.settled()) &&
           e.keyboard.keycode!=ALLEGRO_KEY_ESCAPE && e.keyboard.keycode!=ALLEGRO_KEY_F11) return;
        if(e.keyboard.keycode==ALLEGRO_KEY_ENTER || e.keyboard.keycode==ALLEGRO_KEY_PAD_ENTER) {
            cancelBuild();
            brush.reset();
            selectionStart.reset();
            dragging=attackClick=rejected=false;
            input.clear();
            spawnMessage.clear();
            messageUntil=0;
            typing=true;
            break;
        }
        if(buildKey(e.keyboard.keycode)) break;
        switch (e.keyboard.keycode) {
        case ALLEGRO_KEY_F11: toggleFullscreen(); break;
        case ALLEGRO_KEY_ESCAPE: running = false; break;
        case ALLEGRO_KEY_L: showBars=!showBars; break;
        case ALLEGRO_KEY_K: woodTool=!woodTool; break;
        case ALLEGRO_KEY_M: showSprites=!showSprites; break;
        case ALLEGRO_KEY_Q: showNames = !showNames; break;
        case ALLEGRO_KEY_W: showOccupancy = !showOccupancy; break;
        case ALLEGRO_KEY_R: if (gameMode==Mode::Sandbox && !dragging && selected) rejected=!units.toggleGate(selected); break;
        case ALLEGRO_KEY_1: case ALLEGRO_KEY_2: case ALLEGRO_KEY_3:
        case ALLEGRO_KEY_PAD_1: case ALLEGRO_KEY_PAD_2: case ALLEGRO_KEY_PAD_3: {
            int key=e.keyboard.keycode;
            int slot=key-(key>=ALLEGRO_KEY_PAD_1 ? ALLEGRO_KEY_PAD_1 : ALLEGRO_KEY_1);
            rejected=!units.switchWeapon(team,slot);
            commandError=rejected ? "No Player on this team" : "";
            break;
        }
        case ALLEGRO_KEY_Z:
        case ALLEGRO_KEY_C:
            if(!dragging) {
                auto result=units.setPlayerGates(team,e.keyboard.keycode==ALLEGRO_KEY_Z);
                rejected=result!=Units::GateResult::Done;
                commandError=result==Units::GateResult::NoPlayer ? "No Player on this team" :
                             result==Units::GateResult::Blocked ? "Some gates could not close safely" : "";
            }
            break;
        case buildKeys::spawnMode: if(!dragging) spawnWander=!spawnWander; break;
        case ALLEGRO_KEY_TAB:
            if(!dragging) {
                team=team==Team::Blue ? Team::Red : Team::Blue;
                commandError.clear(); rejected=false;
                selectedUnits.clear(); selected=0; selectionStart.reset(); attackClick=false;
            }
            break;
        case ALLEGRO_KEY_A: if(!dragging && tool==selectTool && !selectedUnits.empty()) attackClick=true; break;
        case buildKeys::siege:
            if(!dragging) {
                attackClick=false;
                rejected=!units.command(selectedUnits,Order::Siege);
                commandError=rejected ? units.navigationStatus() : "";
            }
            break;
        case ALLEGRO_KEY_T: attackClick=false; if (!dragging) for (auto id:selectedUnits) units.stop(id); break;
        case buildKeys::attackOverlay: showAttacks=!showAttacks; break;
        case ALLEGRO_KEY_Y: showBodies=!showBodies; break;
        case ALLEGRO_KEY_U: showRadii=!showRadii; break;
        case ALLEGRO_KEY_OPENBRACE:
            debugType=static_cast<UnitType>((static_cast<int>(debugType)+1)%static_cast<int>(UnitType::Count));
            break;
        case ALLEGRO_KEY_P: showFlow=!showFlow; break;
        case ALLEGRO_KEY_H: showAttackRange=!showAttackRange; break;
        case ALLEGRO_KEY_D: showDetails=!showDetails; break;
        case ALLEGRO_KEY_I: showGoals=!showGoals; break;
        case ALLEGRO_KEY_DELETE:
            if (!dragging) {
                if(selected) {
                    rejected=!units.demolish(selected,team);
                    commandError=rejected?"Only friendly non-Base buildings can be demolished":"";
                }
                if(gameMode==Mode::Sandbox) {
                    for (auto id:selectedUnits) units.remove(id);
                    selectedUnits.clear();
                }
            }
            break;
        case gridKey: grid = !grid; break;
        case overlayKey: overlay = !overlay; break;
        case exportKey: if(gameMode==Mode::Sandbox) { map.write(std::cout); std::cout.flush(); } break;
        }
        break;
    case ALLEGRO_EVENT_KEY_UP:
        keys.at(e.keyboard.keycode)=false;
        break;

    case ALLEGRO_EVENT_MOUSE_ENTER_DISPLAY:
    case ALLEGRO_EVENT_MOUSE_AXES:
    case ALLEGRO_EVENT_MOUSE_BUTTON_DOWN:
    case ALLEGRO_EVENT_MOUSE_BUTTON_UP:
        mouse = {double(e.mouse.x),double(e.mouse.y)};
        inside = mouse.x >= 0 && mouse.y >= 0 && mouse.x < camera.viewportSize().x && mouse.y < camera.viewportSize().y;
        if(units.cards.pending()) {
            if(e.type==ALLEGRO_EVENT_MOUSE_BUTTON_DOWN && e.mouse.button==blockButton) {
                int index=cardAt(mouse);
                if(index>=0) chooseCard(static_cast<std::size_t>(index));
            }
            break;
        }
        if(shopOpen) {
            if(e.type==ALLEGRO_EVENT_MOUSE_BUTTON_DOWN && e.mouse.button==blockButton) shopClick(mouse);
            break;
        }
        if(!typing && e.type==ALLEGRO_EVENT_MOUSE_BUTTON_DOWN &&
           e.mouse.button==blockButton && shopButtonAt(mouse)) {
            toggleShop();
            break;
        }
        if(!typing && e.type==ALLEGRO_EVENT_MOUSE_BUTTON_DOWN &&
           e.mouse.button==blockButton && cardCheatAt(mouse)) {
            openCardCheat();
            break;
        }
        if(typing || match.paused() || match.settled()) break;
        if (!inside) { selectionStart.reset(); dragging = false; wallStroke=false; brush.reset(); lastCell.reset(); break; }
        // Finish even when released over the toolbar or during a camera drag.
        if(wallStroke && e.type==ALLEGRO_EVENT_MOUSE_BUTTON_UP && e.mouse.button==blockButton) {
            paint();
            wallStroke=false;
            lastCell.reset();
            break;
        }
        if (e.type == ALLEGRO_EVENT_MOUSE_BUTTON_DOWN && e.mouse.button == panButton) {
            selectionStart.reset();
            dragging = true;
            brush.reset();
            lastCell.reset();
            break;
        }
        if (dragging) {
            if (e.type == ALLEGRO_EVENT_MOUSE_AXES)
                camera.drag({double(e.mouse.dx),double(e.mouse.dy)});
            if (e.type == ALLEGRO_EVENT_MOUSE_BUTTON_UP && e.mouse.button == panButton)
                dragging = false;
            break;
        }
        if((quickBuild || buildMenu) && e.type==ALLEGRO_EVENT_MOUSE_BUTTON_DOWN && e.mouse.button==clearButton) {
            cancelBuild();
            rejected=false;
            break;
        }
        int button = toolAt(mouse);
        if (button >= 0) {
            selectionStart.reset();
            brush.reset();
            lastCell.reset();
            if (e.type == ALLEGRO_EVENT_MOUSE_BUTTON_DOWN && e.mouse.button == blockButton) {
                cancelBuild();
                attackClick=false;
                commandError.clear();
                if(button==modeButton) {
                    spawnWander=!spawnWander;
                    break;
                }
                tool = button;
                selectedUnits.clear();
                selected = 0;
                rejected = false;
            }
            break;
        }
        if(buildMenu==buildKeys::demolish) {
            if(e.type==ALLEGRO_EVENT_MOUSE_BUTTON_DOWN && e.mouse.button==blockButton) {
                Cell cell=Map::worldToCell(camera.toWorld(mouse));
                rejected=!units.demolish(map.buildingAt(cell),team);
                commandError=rejected?"Only friendly non-Base buildings can be demolished":"";
                if(!rejected) cancelBuild();
            }
            if(e.type!=ALLEGRO_EVENT_MOUSE_AXES) break;
        } else if(buildMenu) break;
        if(quickBuild && isWall(quickBuild->type) && e.type==ALLEGRO_EVENT_MOUSE_BUTTON_DOWN && e.mouse.button==blockButton) {
            wallStroke=true;
            lastCell.reset();
            paint();
            break;
        }
        if(quickBuild && !isWall(quickBuild->type)) {
            if(e.type==ALLEGRO_EVENT_MOUSE_BUTTON_DOWN && e.mouse.button==blockButton) {
                rejected=!placeBuilding(quickBuild->type,Map::worldToCell(camera.toWorld(mouse)));
                if(!rejected) cancelBuild();
            }
            if(e.type!=ALLEGRO_EVENT_MOUSE_AXES) break;
        }
        if(quickBuild && e.type==ALLEGRO_EVENT_MOUSE_BUTTON_DOWN) break;
        if (selectionStart && e.type==ALLEGRO_EVENT_MOUSE_BUTTON_UP && e.mouse.button==blockButton) {
            finishSelection();
            break;
        }
        if (e.type == ALLEGRO_EVENT_MOUSE_BUTTON_DOWN && tool != terrainTool) {
            Cell cell = Map::worldToCell(camera.toWorld(mouse));
            Vec2 world=camera.toWorld(mouse);
            if(tool==selectTool && (e.mouse.button==clearButton || (attackClick && e.mouse.button==blockButton))) {
                auto target=enemyAt(world);
                bool attackMove=e.mouse.button==blockButton && attackClick;
                auto order=target.id ? Order::Attack : attackMove ? Order::Advance : Order::Move;
                if(!target.id && shiftDown())
                    rejected=!units.appendMove(selectedUnits,world,order);
                else
                    rejected=!units.command(selectedUnits,order,world,target);
                commandError=rejected ? units.navigationStatus() : "";
                attackClick=false;
            } else if (e.mouse.button == clearButton) {
                tool = selectTool;
                rejected = false;
            } else if (e.mouse.button == blockButton) {
                if (tool == selectTool) {
                    addSelection=shiftDown();
                    selectionStart=camera.toWorld(mouse);
                } else if(gameMode==Mode::Sandbox && tools[tool].building!=B::Count) {
                    rejected=!placeBuilding(buildType(),cell);
                } else if (gameMode==Mode::Sandbox && tools[tool].unit!=U::Count) {
                    auto type=tools[tool].unit;
                    auto mode=spawnWander && type!=UnitType::Player ? Behavior::Wander : Behavior::Horde;
                    rejected=!units.spawn(type,camera.toWorld(mouse),team,mode);
                }
            }
            break;
        }
        if (e.type == ALLEGRO_EVENT_MOUSE_AXES && e.mouse.dz) {
            camera.zoom(mouse,std::pow(config::zoomStep,e.mouse.dz));
            lastCell.reset();
        }
        if (gameMode==Mode::Sandbox && e.type == ALLEGRO_EVENT_MOUSE_BUTTON_DOWN) {
            if (e.mouse.button == blockButton) brush = Terrain::Blocked;
            if (e.mouse.button == clearButton) brush = Terrain::Walkable;
            lastCell.reset();
        }
        paint();
        if (e.type == ALLEGRO_EVENT_MOUSE_BUTTON_UP &&
            ((e.mouse.button == blockButton && brush == Terrain::Blocked) ||
             (e.mouse.button == clearButton && brush == Terrain::Walkable))) {
            brush.reset();
            lastCell.reset();
        }
        break;
    }
}

void Game::tick() {
    if(match.paused() || match.settled()) return;
    buildings.update(1.0/config::hz);
    units.update(1.0/config::hz);
    for(auto cue:units.soundCues()) audio.play(cue);
    for(const auto& u:units.all()) if(u.removed) selectedUnits.erase(u.id);
    fieldArtView.update(units,buildings,map,1.0/config::hz);
    units.cleanup();
    buildings.cleanup();
    art.update(units,buildings,map,1.0/config::hz);
    if (selected && !buildings.find(selected)) selected = 0;
    bool awaitingPlayer=gameMode==Mode::Survival && !match.playerAlive();
    if(match.tick()) {
        audio.stopMusic();
        spawnJobs.clear();
        typing=false;
        releaseInput();
        return;
    }
    if(gameMode==Mode::Survival) {
        const auto warning=hudWaveWarning(match);
        if(warning.phase!=WaveWarning::Phase::Hidden && warning.wave!=lastWarningWave) {
            lastWarningWave=warning.wave;
            audio.play(SoundCue::HordeWarning);
        }
    }
    if(awaitingPlayer && !selected && selectedUnits.empty())
        if(auto hero=units.player(Team::Blue)) selectedUnits.insert(hero->id);
    if(gameMode==Mode::Survival && units.cards.update(match.elapsed())) {
        audio.play(SoundCue::CardDraw);
        cardResumePaused=false;
        typing=false;
        releaseInput();
        match.pause(true);
        return;
    }
    auto finished=spawnJobs.update(1.0/config::hz);
    if(!finished.empty()) {
        SpawnProgress summary{};
        for(auto p:finished) {
            summary.total+=p.total;
            summary.remaining+=p.remaining;
            summary.stopped|=p.stopped;
            summary.missingTarget|=p.missingTarget;
        }
        reportSpawn(summary);
    }
    if (!focused || typing || dragging || selectionStart) return;
    Vec2 dir{double(keys[ALLEGRO_KEY_RIGHT]-keys[ALLEGRO_KEY_LEFT]),
             double(keys[ALLEGRO_KEY_DOWN]-keys[ALLEGRO_KEY_UP])};
    if (inside && toolAt(mouse)<0) {
        dir.x += (mouse.x >= camera.viewportSize().x-config::edgePixels) - (mouse.x < config::edgePixels);
        dir.y += (mouse.y >= camera.viewportSize().y-config::edgePixels) - (mouse.y < config::edgePixels);
    }
    camera.move({std::clamp(dir.x,-1.,1.), std::clamp(dir.y,-1.,1.)},1.0/config::hz);
    paint();
}

void Game::paint() {
    if(!wallStroke && (gameMode!=Mode::Sandbox || tool!=terrainTool || !brush)) return;
    if(!inside || dragging || toolAt(mouse)>=0) { lastCell.reset(); return; }
    Cell cell = Map::worldToCell(camera.toWorld(mouse));
    if (!map.isInside(cell)) { lastCell.reset(); return; }
    if(wallStroke && lastCell && lastCell->x==cell.x && lastCell->y==cell.y) return;
    rejected=false;
    if(wallStroke) {
        map.visitWallLine(lastCell.value_or(cell),cell,[&](Cell c) {
            if(!wallStroke || (lastCell && lastCell->x==c.x && lastCell->y==c.y)) return;
            if(!buildings.wallAt(c,team) && !placeBuilding(quickBuild->type,c)) rejected=true;
            if(!economy().canAfford(Economy::price(quickBuild->type))) wallStroke=false;
        });
    } else map.visitLine(lastCell.value_or(cell),cell,[&](Cell c) { if (!units.paint(c,*brush)) rejected=true; });
    lastCell = cell;
}

namespace {
struct CardRect { float x,y,w,h; };
CardRect cardRect(Vec2 viewport,std::size_t count,std::size_t index) {
    const float gap=12;
    const float w=std::min(280.f,(float(viewport.x)-32.f-gap*float(count-1))/float(count));
    const float h=180;
    const float total=w*float(count)+gap*float(count-1);
    return {float(viewport.x)*.5f-total*.5f+float(index)*(w+gap),float(viewport.y)*.5f-h*.5f,w,h};
}
}
int Game::cardAt(Vec2 point) const {
    const auto count=units.cards.options().size();
    for(std::size_t i=0;i<count;++i) {
        auto r=cardRect(camera.viewportSize(),count,i);
        if(point.x>=r.x && point.x<=r.x+r.w && point.y>=r.y && point.y<=r.y+r.h)
            return static_cast<int>(i);
    }
    return -1;
}
void Game::chooseCard(std::size_t index) {
    if(units.chooseCard(index)) {
        match.pause(cardResumePaused);
        cardResumePaused=false;
    }
}
void Game::openCardCheat() {
    if(gameMode!=Mode::Survival || match.settled() || !units.cards.forceDraw()) return;
    audio.play(SoundCue::CardDraw);
    cardResumePaused=match.paused();
    typing=false;
    releaseInput();
    match.pause(true);
}
bool Game::cardCheatAt(Vec2 point) const {
    if(gameMode!=Mode::Survival || match.settled() || units.cards.pending()) return false;
    const double center=camera.viewportSize().x*.5;
    return point.x>=center-86 && point.x<=center+86 && point.y>=8 && point.y<=36;
}
void Game::drawCardCheatButton() const {
    if(gameMode!=Mode::Survival || match.settled() || units.cards.pending()) return;
    const float center=float(camera.viewportSize().x)*.5f;
    const auto accent=al_map_rgb(245,193,91);
    al_draw_filled_rectangle(center-86,8,center+86,36,
        cardCheatAt(mouse)?al_map_rgb(56,65,54):al_map_rgb(26,35,37));
    al_draw_rectangle(center-86,8,center+86,36,accent,2);
    al_draw_text(font.get(),accent,center,17,ALLEGRO_ALIGN_CENTER,"CHEAT: DRAW [F7]");
    for(std::size_t i=0;i<cardConfig::info.size();++i) {
        if(units.cards.owned(static_cast<Card>(i))) {
            al_draw_textf(font.get(),al_map_rgb(240,240,230),center,41,ALLEGRO_ALIGN_CENTER,
                          "Active: %s",cardConfig::info[i].name);
            break;
        }
    }
}
namespace {
struct ShopRect {
    float x,y,w,h;
    bool contains(Vec2 point) const {
        return point.x>=x && point.x<=x+w && point.y>=y && point.y<=y+h;
    }
};
struct ShopLayout {
    ShopRect panel{0,0,820,454};
    float scale,offsetX,offsetY;
    explicit ShopLayout(Vec2 view) {
        // 2x at sufficient resolution; keep the entire shop on smaller screens.
        scale=std::max(.1f,std::min({2.f,(float(view.x)-24)/panel.w,(float(view.y)-24)/panel.h}));
        offsetX=(float(view.x)-panel.w*scale)*.5f;
        offsetY=(float(view.y)-panel.h*scale)*.5f;
    }
    Vec2 local(Vec2 point) const { return {(point.x-offsetX)/scale,(point.y-offsetY)/scale}; }
    ShopRect tab(int i) const {
        float w=(panel.w-40)/5;
        return {panel.x+20+i*w,panel.y+62,w-4,33};
    }
    ShopRect item(int row) const { return {panel.x+20,panel.y+107+row*68,panel.w-40,60}; }
    ShopRect buy(int row) const {
        auto r=item(row);
        return {r.x+r.w-132,r.y+10,120,40};
    }
    ShopRect close() const { return {panel.x+panel.w-112,panel.y+14,92,30}; }
};
constexpr const char* shopTabs[]={"TOWERS","HERO","WALLS","BASE","SKILLS"};
void shopFill(ShopRect r,ALLEGRO_COLOR color) {
    al_draw_filled_rectangle(r.x,r.y,r.x+r.w,r.y+r.h,color);
}
void shopBorder(ShopRect r,ALLEGRO_COLOR color) {
    al_draw_rectangle(r.x,r.y,r.x+r.w,r.y+r.h,color,1);
}
}
bool Game::shopButtonAt(Vec2 point) const {
    if(gameMode!=Mode::Survival || match.settled() || units.cards.pending()) return false;
    return ShopRect{float(camera.viewportSize().x)*.5f+94,8,126,28}.contains(point);
}
void Game::toggleShop() {
    if(shopOpen) {
        shopOpen=false;
        releaseInput();
        match.pause(shopWasPaused);
        return;
    }
    if(gameMode!=Mode::Survival || match.settled() || units.cards.pending()) return;
    shopWasPaused=match.paused();
    shopOpen=true;
    shopMessage.clear();
    releaseInput();
    match.pause(true);
}
void Game::shopClick(Vec2 point) {
    ShopLayout layout(camera.viewportSize());
    if(shopButtonAt(point)) { toggleShop(); return; }
    point=layout.local(point);
    if(layout.close().contains(point)) { toggleShop(); return; }
    for(int i=0;i<5;++i) if(layout.tab(i).contains(point)) {
        shopCategory=static_cast<shopConfig::Category>(i);
        shopMessage.clear();
        return;
    }
    int row=0;
    for(std::size_t i=0;i<shopConfig::items.size();++i) {
        const auto& entry=shopConfig::items[i];
        if(entry.category!=shopCategory) continue;
        if(layout.buy(row++).contains(point)) {
            auto item=static_cast<ShopItem>(i);
            if(units.shop.maxed(item)) shopMessage="Already fully purchased.";
            else if(units.buyShopItem(item)) {
                shopMessage=std::string("Purchased: ")+entry.name;
                audio.play(SoundCue::ShopBuy);
            }
            else shopMessage="Not enough gold.";
            return;
        }
    }
}
void Game::drawShopButton() const {
    if(gameMode!=Mode::Survival || match.settled() || units.cards.pending()) return;
    ShopRect r{float(camera.viewportSize().x)*.5f+94,8,126,28};
    auto accent=al_map_rgb(108,220,215);
    shopFill(r,shopButtonAt(mouse)?al_map_rgb(40,75,76):al_map_rgb(26,35,37));
    shopBorder(r,accent);
    al_draw_text(font.get(),accent,r.x+r.w*.5f,r.y+9,ALLEGRO_ALIGN_CENTER,"SHOP [F8]");
}
void Game::drawShop() const {
    if(!shopOpen) return;
    auto view=camera.viewportSize();
    ShopLayout layout(view);
    auto panel=layout.panel;
    auto f=font.get();
    auto white=al_map_rgb(238,245,242), muted=al_map_rgb(159,179,181);
    auto gold=al_map_rgb(245,193,91), teal=al_map_rgb(108,220,215);
    al_draw_filled_rectangle(0,0,float(view.x),float(view.y),al_map_rgba(8,14,18,210));
    const ALLEGRO_TRANSFORM previous=*al_get_current_transform();
    ALLEGRO_TRANSFORM transform;
    al_identity_transform(&transform);
    al_scale_transform(&transform,layout.scale,layout.scale);
    al_translate_transform(&transform,layout.offsetX,layout.offsetY);
    al_use_transform(&transform);
    const Vec2 localMouse=layout.local(mouse);
    shopFill(panel,al_map_rgb(21,33,40));
    shopBorder(panel,teal);
    al_draw_text(f,white,panel.x+20,panel.y+17,0,"FORTRESS SHOP");
    if(units.economy.infinite()) al_draw_text(f,gold,panel.x+20,panel.y+37,0,"Gold: Unlimited");
    else al_draw_textf(f,gold,panel.x+20,panel.y+37,0,"Gold: %lld",static_cast<long long>(units.economy.balance()));
    auto close=layout.close();
    shopFill(close,al_map_rgb(58,69,73));
    shopBorder(close,muted);
    al_draw_text(f,white,close.x+close.w*.5f,close.y+10,ALLEGRO_ALIGN_CENTER,"CLOSE [ESC]");
    for(int i=0;i<5;++i) {
        auto tab=layout.tab(i);
        bool active=i==static_cast<int>(shopCategory);
        shopFill(tab,active?al_map_rgb(34,84,85):al_map_rgb(34,47,55));
        shopBorder(tab,active?teal:muted);
        al_draw_text(f,active?teal:white,tab.x+tab.w*.5f,tab.y+12,ALLEGRO_ALIGN_CENTER,shopTabs[i]);
    }
    int row=0;
    for(std::size_t i=0;i<shopConfig::items.size();++i) {
        const auto& entry=shopConfig::items[i];
        if(entry.category!=shopCategory) continue;
        auto item=static_cast<ShopItem>(i);
        auto r=layout.item(row), buy=layout.buy(row++);
        bool maxed=units.shop.maxed(item);
        bool afford=units.economy.canAfford(units.shop.price(item));
        shopFill(r,al_map_rgb(34,47,55));
        al_draw_text(f,white,r.x+12,r.y+9,0,entry.name);
        al_draw_text(f,muted,r.x+12,r.y+25,0,entry.description);
        if(entry.maxLevel==1) al_draw_text(f,teal,r.x+12,r.y+42,0,maxed?"UNLOCKED":"Permanent for this match");
        else al_draw_textf(f,teal,r.x+12,r.y+42,0,"Level %d / %d",units.shop.level(item),entry.maxLevel);
        auto accent=maxed?muted:(afford?gold:al_map_rgb(220,125,110));
        shopFill(buy,maxed?al_map_rgb(45,54,58):(afford && buy.contains(localMouse)?al_map_rgb(91,79,43):al_map_rgb(26,35,40)));
        shopBorder(buy,accent);
        if(maxed) al_draw_text(f,accent,buy.x+buy.w*.5f,buy.y+15,ALLEGRO_ALIGN_CENTER,entry.maxLevel==1?"OWNED":"MAX LEVEL");
        else al_draw_textf(f,accent,buy.x+buy.w*.5f,buy.y+15,ALLEGRO_ALIGN_CENTER,"BUY %d G",units.shop.price(item));
    }
    al_draw_text(f,muted,panel.x+20,panel.y+388,0,"Upgrades affect current and future Blue units of the same type.");
    al_draw_text(f,muted,panel.x+20,panel.y+404,0,"Purchased skills attack automatically and are separate from cards.");
    al_draw_text(f,shopMessage=="Not enough gold."?al_map_rgb(220,125,110):gold,panel.x+20,panel.y+424,0,shopMessage.c_str());
    al_use_transform(&previous);
}

void Game::drawCardMenu() const {
    const auto& options=units.cards.options();
    if(options.empty()) return;
    auto viewport=camera.viewportSize();
    al_draw_filled_rectangle(0,0,float(viewport.x),float(viewport.y),al_map_rgba(10,15,20,205));
    auto f=font.get();
    const auto white=al_map_rgb(240,240,230), muted=al_map_rgb(182,194,189);
    const float center=float(viewport.x)*.5f, top=float(viewport.y)*.5f-90;
    al_draw_text(f,white,center,top-50,ALLEGRO_ALIGN_CENTER,"CHOOSE ONE CARD - REPLACES CURRENT CARD");
    al_draw_textf(f,muted,center,top-30,ALLEGRO_ALIGN_CENTER,
        "Weapon upgrades attach to: %s",balance::playerWeapons[units.cardWeaponSlot()].name);
    int hovered=cardAt(mouse);
    for(std::size_t i=0;i<options.size();++i) {
        auto r=cardRect(viewport,options.size(),i);
        const auto& info=cardConfig::info[static_cast<std::size_t>(options[i])];
        auto accent=info.independent ? al_map_rgb(108,220,215) : al_map_rgb(241,190,94);
        float cx=r.x+r.w*.5f;
        al_draw_filled_rectangle(r.x,r.y,r.x+r.w,r.y+r.h,al_map_rgb(28,39,45));
        al_draw_rectangle(r.x,r.y,r.x+r.w,r.y+r.h,accent,hovered==static_cast<int>(i)?4:2);
        al_draw_textf(f,accent,cx,r.y+12,ALLEGRO_ALIGN_CENTER,"%d",static_cast<int>(i)+1);
        al_draw_text(f,white,cx,r.y+36,ALLEGRO_ALIGN_CENTER,info.name);
        al_draw_text(f,accent,cx,r.y+55,ALLEGRO_ALIGN_CENTER,info.independent?"INDEPENDENT SKILL":"WEAPON UPGRADE");
        al_draw_text(f,muted,cx,r.y+82,ALLEGRO_ALIGN_CENTER,info.line1);
        al_draw_text(f,muted,cx,r.y+99,ALLEGRO_ALIGN_CENTER,info.line2);
        al_draw_text(f,muted,cx,r.y+116,ALLEGRO_ALIGN_CENTER,info.line3);
        al_draw_text(f,white,cx,r.y+151,ALLEGRO_ALIGN_CENTER,"SELECT");
    }
    al_draw_text(f,white,center,top+200,ALLEGRO_ALIGN_CENTER,"Click a card or press 1 / 2 / 3");
}

void Game::render() {
    if(auto screen=menuScreen()) {
        menuArt.draw(*screen,camera.viewportSize(),mouse,font.get());
        al_flip_display();
        return;
    }
    const auto ground = al_map_rgb(55,141,87), blocked = al_map_rgb(184,71,65);
    const auto line = al_map_rgb(38,54,51);
    al_clear_to_color(al_map_rgb(22,27,29));
    Vec2 a = camera.toScreen({0,0});
    Vec2 b = camera.toScreen({double(map.width()),double(map.height())});
    // A future background bitmap uses this same destination rectangle.
    fill(a,b,ground);
    mountains.prepare(map,showSprites);
    if (overlay) {
        for (int y=0; y<map.height(); ++y) {
            for (int x=0; x<map.width(); ++x) {
                if (!map.isWalkable({x,y}) && !mountains.covers({x,y}))
                    fill(camera.toScreen({double(x),double(y)}),
                         camera.toScreen({double(x+1),double(y+1)}),blocked);
            }
        }
    }
    if (grid) {
        for (int x=0; x<=map.width(); ++x) {
            float px = float(camera.toScreen({double(x),0}).x);
            al_draw_line(px,float(a.y),px,float(b.y),line,1);
        }
        for (int y=0; y<=map.height(); ++y) {
            float py = float(camera.toScreen({0,double(y)}).y);
            al_draw_line(float(a.x),py,float(b.x),py,line,1);
        }
    }
    int count=gatherItems();
    drawObjects();
    if(showSprites) art.drawEffects(camera,buildings,units);
    if(showFlow) drawFlow();
    for(const auto& effect:units.effects()) {
        if(effect.kind==CombatEffect::WaveShot && effect.cardFx==CardFx::Wave) {
            cardArt.drawWaveFront(camera,effect,showSprites);
            continue;
        }
        if(showSprites && cardArt.drawEffect(camera,effect)) continue;
        if(effect.kind==CombatEffect::CardGroup) continue;
        if(showSprites && (art.replacesMarker(effect) ||
            (effect.buildingId && effect.kind==CombatEffect::Death && fieldArtView.ready(effect.buildingType)))) continue;
        if(effect.kind==CombatEffect::CardExplosion || effect.kind==CombatEffect::Burning) {
            Vec2 pos=camera.toScreen(effect.to);
            float radius=float(camera.pixelsPerTile()*(effect.kind==CombatEffect::Burning?.45:effect.radius));
            al_draw_filled_ellipse(float(pos.x),float(pos.y),radius,radius*float(camera.groundRatio()),al_map_rgba(255,100,22,100));
            al_draw_ellipse(float(pos.x),float(pos.y),radius,radius*float(camera.groundRatio()),al_map_rgb(255,166,48),3);
            continue;
        }
        if(effect.kind==CombatEffect::BeamShot || effect.kind==CombatEffect::WaveShot ||
           effect.kind==CombatEffect::CardBullet || effect.kind==CombatEffect::CardShell) {
            Vec2 start=camera.toScreen(effect.from),end=camera.toScreen(effect.to);
            float ax=float(start.x),ay=float(start.y),bx=float(end.x),by=float(end.y);
            if(effect.kind==CombatEffect::BeamShot) {
                al_draw_line(ax,ay,bx,by,al_map_rgb(65,190,250),float(camera.pixelsPerTile()*.8));
                al_draw_line(ax,ay,bx,by,al_map_rgb(225,255,255),3);
            } else if(effect.kind==CombatEffect::WaveShot) {
                float dx=bx-ax,dy=by-ay,len=std::max(1.f,std::hypot(dx,dy));
                float px=ax,py=ay;
                for(int i=1;i<=32;++i) {
                    float t=i/32.f;
                    float wave=std::sin(t*6*3.14159265f)*float(camera.pixelsPerTile()*.45);
                    float x=ax+dx*t-dy/len*wave,y=ay+dy*t+dx/len*wave;
                    al_draw_line(px,py,x,y,al_map_rgba(132,120,255,140),float(camera.pixelsPerTile()*.65));
                    al_draw_line(px,py,x,y,al_map_rgb(211,203,255),2);
                    px=x; py=y;
                }
            } else if(effect.kind==CombatEffect::CardShell) {
                al_draw_line(ax,ay,bx,by,al_map_rgb(255,153,53),5);
                al_draw_filled_circle(bx,by,5,al_map_rgb(255,200,68));
            } else al_draw_line(ax,ay,bx,by,al_map_rgb(255,225,100),2);
            continue;
        }
        if(effect.kind==CombatEffect::Blast) {
            if(gameMode==Mode::Sandbox ? showAttacks : showAttackRange) drawDamageArea(camera,effect.area);
            continue;
        }
        if(gameMode==Mode::Survival && effect.kind==CombatEffect::Death &&
           !effect.buildingId && effect.victimTeam==Team::Red) continue;
        if(effect.kind==CombatEffect::Shot &&
           (!showAttacks || (gameMode==Mode::Survival && effect.buildingId))) continue;
        auto origin=camera.toScreen(effect.from),impact=camera.toScreen(effect.to);
        float x=float(impact.x),y=float(impact.y);
        float radius=float(camera.pixelsPerTile()*effect.radius);
        if(effect.kind==CombatEffect::Shot)
            al_draw_line(float(origin.x),float(origin.y),x,y,al_map_rgb(255,220,90),2);
        else al_draw_ellipse(x,y,radius,radius*float(camera.groundRatio()),
               effect.kind==CombatEffect::Death ? al_map_rgb(220,66,80) : al_map_rgb(255,245,230),2);
    }
    if(showSprites) cardArt.drawBurning(camera,units,match.elapsed());
    for(const auto& item:renderItems)
        if(item.building && (item.kind==RenderItem::Structure || item.kind==RenderItem::Ground))
            drawBuildingInfo(*item.building);
    drawUnitInfo();
    drawTools();
    if(showDetails && !selectedUnits.empty()) drawUnitDebug();
    drawClock();
    if(!match.settled() && (typing || spawnJobs.active() || al_get_time()<messageUntil)) {
        double y=camera.viewportSize().y-32;
        fill({6,y},{camera.viewportSize().x-6,y+26},al_map_rgb(20,26,35));
        std::string consoleLine=typing?"> "+input+"_":spawnMessage;
        if(!typing && spawnJobs.active()) {
            if(al_get_time()>=messageUntil) consoleLine.clear();
            consoleLine+="  Jobs: "+std::to_string(spawnJobs.active())+"  Left: "+std::to_string(spawnJobs.pending());
        }
        al_draw_text(font.get(),al_map_rgb(255,223,110),14,float(y+8),0,consoleLine.c_str());
    }
    ++frameCount;
    double now = al_get_time();
    if (now - sampleStart >= 0.5) {
        fps = int(frameCount / (now-sampleStart)+0.5);
        frameCount = 0;
        sampleStart = now;
    }
    std::ostringstream label;
    label << "Last Fortress | " << (team==Team::Blue ? "Blue" : "Red") << (attackClick ? " | A-move click | " : " | ") << tools[tool].label << " | " << count << " buildings | " << units.all().size() << " units (" << selectedUnits.size() << " selected) | " << fps << " FPS";
    if (const Building* item = buildings.find(selected)) {
        label << " | selected #" << selected << " " << buildingName(item->type())
              << " | " << item->footprint().size() << "x" << item->footprint().size()
              << (item->blocksMovement() ? " blocking" : " passable") << " | Price " << buildingTemplate(item->type()).buildPrice;
    }
    if (selectedUnits.size()==1) {
        for (const auto& unit:units.all()) if (selectedUnits.count(unit.id)) {
            label << " | " << unitStats(unit.type).name << " #" << unit.id
                  << (unit.target && unit.waitSeconds>=0 ? " Waiting" : unit.target ? " Moving" : " Idle") << " | HP " << unit.hp()
                  << " | speed " << std::fixed << std::setprecision(2)
                  << std::hypot(unit.velocity.x,unit.velocity.y);
            break;
        }
    }
    if (showFlow) {
        auto route=debugRoute();
        const auto& nav=route ? units.navigation(*route) : units.navigation(debugType);
        if(route) {
            const char* orders[]={"Move","A-move","Attack","Multi-target A-move"};
            label<<" | "<<orders[static_cast<int>(route->order)];
            if(route->object.id) label<<" #"<<route->object.id;
            else if(route->order!=Order::Siege) label<<" ("<<route->point.x<<","<<route->point.y<<")";
        }
        label << " | Flow " << unitStats(debugType).name << " " << config::navSpacing << " / " << nav.walkable.size() << " nodes"
              << std::fixed << std::setprecision(1) << " | grid " << nav.buildMs
              << " ms / field " << (route?route->field.buildMs:0) << " ms";
    }
    if (showFlow || rejected) label << " | " << units.navigationStatus();
    if (rejected) label << " | Action blocked";
    if (inside) {
        Vec2 world = camera.toWorld(mouse);
        Cell cell = Map::worldToCell(world);
        label << std::fixed << std::setprecision(2) << " | world " << world.x << ", " << world.y
              << " | cell " << cell.x << ", " << cell.y << " | "
              << (!map.isInside(cell) ? "Outside" : map.isWalkable(cell) ? "Walkable" : "Blocked");
    }
    if (label.str()!=title) { title=label.str(); al_set_window_title(display.get(),title.c_str()); }
    if(gameMode==Mode::Survival) hudArt.draw(camera,match,units,font.get(),now);
    drawCardCheatButton();
    drawShopButton();
    drawCardMenu();
    drawShop();
    al_flip_display();
}

int Game::gatherItems() {
    renderItems.clear();
    for(std::size_t i=0;i<terrainLayout::mountains.size();++i) {
        const auto& region=terrainLayout::mountains[i];
        if(mountains.visible(i))
            renderItems.push_back({region.y+region.h-.5,RenderItem::Mountain,std::uint64_t(i)});
    }
    int count=0;
    buildings.forEachAlive([&](const Building& b) {
        ++count;
        const auto& area=b.footprint();
        auto a=area.anchor();
        auto p=camera.toScreen({double(a.x),double(a.y)});
        double width=area.size()*camera.pixelsPerTile();
        double margin=showSprites && (art.ready(b.type()) || fieldArtView.ready(b.type())) ? 3*width : 0;
        auto view=camera.viewportSize();
        if(p.x+width+margin<=0 || p.y+width*camera.groundRatio()+margin<=0 ||
           p.x-margin>=view.x || p.y-margin>=view.y) return;
        if(showSprites && isWall(b.type()) && fieldArtView.ready(b.type()))
            fieldArtView.links(renderItems,b,buildings);
        auto kind=b.type()==B::ElectricTrap?RenderItem::Ground:RenderItem::Structure;
        renderItems.push_back({buildingDepth(area,art.depthOffset(b.type())),kind,b.id(),&b});
    });
    for(const auto& u:units.all()) if(!u.removed)
        renderItems.push_back({u.position.y,RenderItem::Actor,u.id,nullptr,&u});
    if(showSprites) {
        art.gather(renderItems,map);
        fieldArtView.gather(renderItems,map);
    }
    std::sort(renderItems.begin(),renderItems.end());
    return count;
}

void Game::drawObjects() const {
    for(const auto& item:renderItems) {
        if(item.kind==RenderItem::Mountain) {
            mountains.draw(camera,std::size_t(item.id));
        } else if(item.kind==RenderItem::Ruin || item.kind==RenderItem::Corpse || item.kind==RenderItem::Impact) {
            fieldArtView.drawItem(camera,item);
        } else if(item.building) {
            const auto& b=*item.building;
            if(showSprites && art.ready(b.type())) art.drawBuilding(camera,b);
            else if(showSprites && fieldArtView.ready(b.type())) fieldArtView.drawItem(camera,item);
            else if(showOccupancy) {
                auto a=b.footprint().anchor();
                double side=b.footprint().size();
                fill(camera.toScreen({double(a.x),double(a.y)}),camera.toScreen({a.x+side,a.y+side}),al_map_rgb(104,109,117));
            }
        } else if(item.unit) {
            if(!showBodies) continue;
            const auto& u=*item.unit;
            if(showSprites && u.type==UnitType::Player && fieldArtView.playerReady()) {
                fieldArtView.drawPlayer(camera,u,art);
                continue;
            }
            if(showSprites && fieldArtView.drawZombie(camera,u)) continue;
            auto p=camera.toScreen(u.position);
            double r=unitStats(u.type).radius;
            Vec2 tip=camera.toScreen({u.position.x+r*u.facing.x,u.position.y+r*u.facing.y});
            float rx=float(r*camera.pixelsPerTile());
            al_draw_filled_ellipse(float(p.x),float(p.y),rx,rx*float(camera.groundRatio()),factionColor(u.team));
            al_draw_line(float(p.x),float(p.y),float(tip.x),float(tip.y),al_map_rgb(120,230,248),2);
        } else art.drawItem(camera,item);
    }
}

void Game::drawBuildingInfo(const Building& building) const {
    const auto white=al_map_rgb(255,255,255);
    const auto& area=building.footprint();
    Cell start=area.anchor();
    Vec2 tl=camera.toScreen({double(start.x),double(start.y)});
    Vec2 br=camera.toScreen({double(start.x+area.size()),double(start.y+area.size())});
    bool sprite=showSprites && art.ready(building.type());
    double top=sprite?art.barTop(camera,building):tl.y;
    if(showSprites && fieldArtView.ready(building.type())) {
        top=fieldArtView.barTop(camera,building);
        sprite=true;
    }
    if(sprite && showOccupancy) outline(tl,br,al_map_rgb(188,201,210),false);
    if(showBars) healthBar(float(tl.x),float(top),float(br.x-tl.x),building.hp()/building.maxHP(),building.team);
    if (showNames) {
        const char* name = buildingName(building.type());
        if (isGate(building.type())) name = building.blocksMovement() ? "Shut" : "Open";
        // At distant zoom a single glyph fits inside even a one-cell footprint.
        char glyph[] = {name[0],0};
        if (al_get_text_width(font.get(),name)>br.x-tl.x) name = glyph;
        al_draw_text(font.get(),white,float((tl.x+br.x)/2),float(sprite ? top-10 : (tl.y+br.y-8)/2),ALLEGRO_ALIGN_CENTER,name);
    }
    if(gameMode==Mode::Sandbox && showAttacks && isTower(building.type())) {
        Vec2 p=camera.toScreen(area.center());
        float x=float(p.x),y=float(p.y),r=float((br.x-tl.x)*.65);
        float dx=float(building.facing.x),dy=float(building.facing.y*camera.groundRatio());
        auto cyan=al_map_rgb(98,242,255);
        al_draw_line(x+dx*r*.35f,y+dy*r*.35f,x+dx*r,y+dy*r,cyan,2);
        al_draw_filled_circle(x+dx*r,y+dy*r,3,cyan);
    }
    if(showAttackRange && selected==building.id() && isTower(building.type())) {
        const float rx=float(units.buildingWeapon(building).range*camera.pixelsPerTile());
        const float ry=rx*float(camera.groundRatio());
        // Acquisition uses distance to the square footprint.
        al_draw_rounded_rectangle(float(tl.x)-rx,float(tl.y)-ry,float(br.x)+rx,float(br.y)+ry,
                                  rx,ry,al_map_rgb(98,242,255),1);
    }
    if (selected==building.id()) outline(tl,br,al_map_rgb(255,222,98),false);
}

void Game::drawClock() const {
    std::ostringstream line;
    auto time=[&](int t){ line<<t/60<<":"<<std::setw(2)<<std::setfill('0')<<t%60; };
    if(match.paused()) line<<"PAUSED   ";
    if(gameMode==Mode::Sandbox) line<<"Sandbox";
    else {
        if(match.settled()) line<<(match.result()==Survival::Result::Victory?"VICTORY   ":"DEFEAT   ");
        time(int(match.elapsed()));
        line<<"   Left ";
        time(int(std::ceil(match.remaining())));
        line<<"   Wave "<<match.currentWave()<<"/"<<std::size(survivalConfig::waves);
        if(auto next=match.nextWaveTime()) {
            line<<"   Next ";
            time(*next);
            for(int i:match.nextDirections()) line<<" "<<spawnConfig::zones[i].name;
        }
        line<<"   Zombies "<<match.alive();
    }
    if(!match.settled()) line<<(match.paused()?"   Space: resume":"   Space: pause");
    line<<(gameMode==Mode::Sandbox?"   F5: play this map   F6: reset sandbox":"   F5: new game");
    if(units.godMode()) line<<"   GOD";
    if(gameMode==Mode::Survival && !match.settled() && !match.playerAlive()) {
        if(match.respawnRemaining()>0) line<<"   Respawn "<<int(std::ceil(match.respawnRemaining()))<<"s";
        else line<<"   Waiting for space";
    }
    if(showFlow) line<<"   wallMultiplier="<<combat::wallMultiplier;
    line<<"   $"<<economy().balance();
    if(economy().infinite()) line<<" Unlimited";
    else if(economy().sandbox()) line<<" Free build";
    auto type=buildType();
    if(type!=B::Count) line<<"   Cost $"<<Economy::price(type);
    double y=camera.viewportSize().y-59;
    fill({6,y},{camera.viewportSize().x-6,y+23},al_map_rgb(20,26,35));
    al_draw_text(font.get(),al_map_rgb(245,234,178),14,float(y+7),0,line.str().c_str());
}

void Game::drawTools() const {
    const auto white = al_map_rgb(255,255,255);
    auto type=buildType();
    if(buildMenu==buildKeys::demolish && inside && !dragging && toolAt(mouse)<0) {
        auto b=buildings.find(map.buildingAt(Map::worldToCell(camera.toWorld(mouse))));
        if(b && b->team==team && b->type()!=B::Base && (economy().sandbox() || team==Team::Blue)) {
            auto c=b->footprint().anchor();
            double side=b->footprint().size();
            outline(camera.toScreen({double(c.x),double(c.y)}),camera.toScreen({c.x+side,c.y+side}),
                    al_map_rgb(255,85,80),false);
        }
    }
    if (inside && !dragging && type!=B::Count && !wallStroke && toolAt(mouse)<0) {
        Cell anchor = Map::worldToCell(camera.toWorld(mouse));
        if (map.isInside(anchor)) {
            int side = buildingTemplate(type).size;
            if(showSprites && art.ready(type)) art.drawPreview(camera,type,Footprint(anchor,side).center());
            bool valid=units.canPlace(type,anchor,team);
            if(showSprites && fieldArtView.ready(type) && (!isGate(type) || valid))
                fieldArtView.preview(camera,type,anchor,team,map,buildings);
            auto color = valid ? al_map_rgb(184,255,173) : al_map_rgb(255,85,80);
            outline(camera.toScreen({double(anchor.x),double(anchor.y)}),
                    camera.toScreen({double(anchor.x+side),double(anchor.y+side)}),color,true);
        }
    }
    bool sandbox=gameMode==Mode::Sandbox;
    int helpY=sandbox?sandboxHelpY:panelY;
    al_draw_textf(font.get(),white,panelX,helpY+2,0,
                 "%sA + LMB: attack-move   %s: strategic targets   T: stop   %s: demolish   Enter: spawn / money / god",
                 sandbox?"Tab: team   ":"",
                 al_keycode_to_name(buildKeys::siege),al_keycode_to_name(buildKeys::demolish));
    al_draw_textf(font.get(),white,panelX,helpY+14,0,
                 "Shift: select / queue move   I: orders   H: range   D: stats   %s: attacks   M: sprites   L: HP",al_keycode_to_name(buildKeys::attackOverlay));
    al_draw_textf(font.get(),white,panelX,helpY+26,0,
                 "Player: 1/2/3 weapon   Z open / C close   %s%s: walls   %s: defense",
                 sandbox?(woodTool?"R: gate   K: Wood   ":"R: gate   K: Stone   "):"",al_keycode_to_name(buildKeys::menu),al_keycode_to_name(buildKeys::defense));
    auto yellow=al_map_rgb(255,216,90);
    if(buildMenu==buildKeys::demolish) {
        al_draw_text(font.get(),yellow,panelX,helpY+38,0,"Demolish: click a friendly building   RMB/Esc: cancel");
    } else if(buildMenu) {
        int x=panelX;
        for(const auto& choice:buildKeys::choices) {
            if(choice.prefix!=buildMenu) continue;
            al_draw_textf(font.get(),yellow,float(x),helpY+38,0,"%s %s $%d",
                          al_keycode_to_name(choice.key),buildingName(choice.type),Economy::price(choice.type));
            x+=198;
        }
    } else if(quickBuild)
        al_draw_textf(font.get(),yellow,panelX,helpY+38,0,"%s: %s   RMB/Esc: cancel",buildingName(type),
                      isWall(type)?"hold LMB and drag to build":"click to place");
    if(rejected && !commandError.empty())
        al_draw_text(font.get(),al_map_rgb(255,216,90),panelX,helpY+50,0,commandError.c_str());
    if(!sandbox) return;
    for (int i=0; i<toolCount; ++i) {
        int x=panelX+i%3*buttonW, y=panelY+i/3*buttonH;
        fill({double(x),double(y)},{double(x+buttonW-1),double(y+buttonH-1)},
             i==tool ? al_map_rgb(42,93,141) : al_map_rgb(33,40,48));
        const char* label=tools[i].label;
        if(i==modeButton) {
            al_draw_textf(font.get(),white,float(x+buttonW/2),float(y+8),ALLEGRO_ALIGN_CENTER,"%s: %s",
                          al_keycode_to_name(buildKeys::spawnMode),spawnWander?"Wander":"Horde");
            continue;
        }
        if(woodTool && isWall(tools[i].building)) label="WoodWall";
        if(woodTool && isGate(tools[i].building)) label="WoodGate";
        al_draw_text(font.get(),white,float(x+buttonW/2),float(y+8),ALLEGRO_ALIGN_CENTER,label);
    }
}

void Game::finishSelection() {
    commandError.clear();
    rejected=false;
    Vec2 a=*selectionStart, b=camera.toWorld(mouse);
    selectionStart.reset();
    if(!addSelection) selectedUnits.clear();
    UnitId clicked=0;
    selected=0;
    Vec2 px=camera.toScreen(a);
    bool box=std::hypot(mouse.x-px.x,mouse.y-px.y)>4;
    double nearest=1e30;
    for (const auto& unit:units.all()) {
        if (unit.removed || unit.team!=team) continue;
        double r=unitStats(unit.type).radius;
        if (box) {
            double x=std::clamp(unit.position.x,std::min(a.x,b.x),std::max(a.x,b.x));
            double y=std::clamp(unit.position.y,std::min(a.y,b.y),std::max(a.y,b.y));
            if (std::hypot(x-unit.position.x,y-unit.position.y)<=r) selectedUnits.insert(unit.id);
        } else if (!keys[ALLEGRO_KEY_ALT] && !keys[ALLEGRO_KEY_ALTGR]) {
            double d=std::hypot(b.x-unit.position.x,b.y-unit.position.y);
            if (d<=r && d<nearest) { clicked=unit.id; nearest=d; }
        }
    }
    if(clicked) {
        if(addSelection && selectedUnits.count(clicked)) selectedUnits.erase(clicked);
        else selectedUnits.insert(clicked);
    } else if (!box && !addSelection) {
        auto id=map.buildingAt(Map::worldToCell(b));
        if (auto item=buildings.find(id); item && item->team==team) selected=id;
    }
    // Follow the selected group when the previous size has no representative.
    const Unit* first=nullptr;
    for(const auto& unit:units.all()) if(selectedUnits.count(unit.id)) {
        if(unit.type==debugType) return;
        if(!first) first=&unit;
    }
    if(first) debugType=first->type;
}

TargetId Game::enemyAt(Vec2 p) const {
    for(const auto& u:units.all()) if(!u.removed && u.team!=team &&
        std::hypot(p.x-u.position.x,p.y-u.position.y)<=unitStats(u.type).radius) return {false,u.id};
    auto b=buildings.find(map.buildingAt(Map::worldToCell(p)));
    if(b && b->team!=team) return {true,b->id()};
    return {};
}
const Route* Game::debugRoute() const {
    for(const auto& u:units.all()) if(selectedUnits.count(u.id) && u.type==debugType && u.route) return u.route.get();
    return units.observedRoute(debugType,gameMode==Mode::Survival ? Team::Red : team);
}
void Game::drawFlow() const {
    auto route=debugRoute();
    if(!route) return;
    const auto& navigation=units.navigation(*route);
    const auto& field=route->field;
    if (!field.goal || navigation.revision!=map.walkRevision()) return;
    const auto arrows=al_map_rgb(114,238,245);
    double step=camera.pixelsPerTile()*config::navSpacing;
    int stride=std::max(1,int(std::ceil(14/step)));
    for (int y=0;y<navigation.rows;y+=stride) for (int x=0;x<navigation.columns;x+=stride) {
        int i=navigation.index(x,y);
        Vec2 p=camera.toScreen(navigation.point(i));
        if(p.x<0 || p.x>=camera.viewportSize().x || p.y<0 || p.y>=camera.viewportSize().y) continue;
        float sx=float(p.x),sy=float(p.y);
        int j=field.next[i];
        if (j<0) {
            if(i!=field.root) al_draw_filled_circle(sx,sy,2,navigation.walkable[i] ?
                al_map_rgb(245,171,70) : al_map_rgb(84,31,48));
            continue;
        }
        Vec2 q=camera.toScreen(navigation.point(j));
        double length=std::hypot(q.x-p.x,q.y-p.y);
        float dx=float((q.x-p.x)/length),dy=float((q.y-p.y)/length);
        float ex=sx+6*dx,ey=sy+6*dy;
        al_draw_line(sx-3*dx,sy-3*dy,ex,ey,arrows,1);
        al_draw_line(ex,ey,ex-3*dx+2*dy,ey-3*dy-2*dx,arrows,1);
        al_draw_line(ex,ey,ex-3*dx-2*dy,ey-3*dy+2*dx,arrows,1);
    }
    auto mark=[&](Vec2 world){
        Vec2 target=camera.toScreen(world);
        al_draw_circle(float(target.x),float(target.y),7,al_map_rgb(255,219,90),2);
    };
    if(route->goals.empty()) mark(route->point);
    else for(const auto& goal:route->goals) mark(goal.center);
}

void Game::drawUnitInfo() const {
    auto hero=units.player(team);
    const auto gold=al_map_rgb(255,216,90), cyan=al_map_rgb(120,230,248);
    const double scale=camera.pixelsPerTile();
    const float ratio=float(camera.groundRatio());
    for (const auto& u:units.all()) {
        if (u.removed) continue;
        auto& stats=unitStats(u.type);
        Vec2 p=camera.toScreen(u.position);
        float x=float(p.x),y=float(p.y),r=float(stats.radius*scale);
        int skin=showSprites && showBodies?fieldArtView.variant(u):-1;
        float top=skin<0?y-r*ratio:y-float(fieldArt::zombieHeight[skin]*fieldArt::zombieScale[skin]*scale/fieldArt::tileReference);
        if(showSprites && showBodies && u.type==UnitType::Player && fieldArtView.playerReady())
            top=y-float(fieldArt::playerHeight*scale/fieldArt::playerReference);
        if(showBars) healthBar(x-r,top-5,2*r,u.hp()/stats.maxHP,u.team);
        if (showRadii) {
            al_draw_ellipse(x,y,r,r*ratio,cyan,1);
            al_draw_ellipse(x,y,float(stats.separation*scale),float(stats.separation*scale*ratio),al_map_rgb(226,130,212),1);
        }
        bool selectedUnit=selectedUnits.count(u.id)!=0;
        if(showAttackRange && (selectedUnit || &u==hero)) {
            float range=float((stats.radius+u.currentWeapon().range)*scale);
            al_draw_ellipse(x,y,range,range*ratio,al_map_rgb(255,159,94),1);
        }
        if(selectedUnit) {
            if(gameMode==Mode::Sandbox) al_draw_ellipse(x,y,r+2,r*ratio+2,gold,2);
            if(showGoals && u.route) {
                Vec2 from=p;
                auto segment=[&](Vec2 world,ALLEGRO_COLOR color) {
                    Vec2 to=camera.toScreen(world);
                    al_draw_line(float(from.x),float(from.y),float(to.x),float(to.y),color,2);
                    al_draw_circle(float(to.x),float(to.y),5,color,2);
                    from=to;
                };
                if(u.route->order!=Order::Siege) {
                    Vec2 goal=u.route->order==Order::Attack && !u.route->goals.empty()
                        ? u.route->goals.front().center : *u.target;
                    segment(goal,gold);
                }
                for(const auto& next:u.queuedOrders)
                    segment(next.destination,next.order==Order::Advance ? al_map_rgb(255,108,66) : cyan);
            }
        }
        if (showNames) al_draw_textf(font.get(),cyan,x,top-10,ALLEGRO_ALIGN_CENTER,
                                    "%s%s #%llu",u.wander ? "[W] " : "",stats.name,static_cast<unsigned long long>(u.id));
    }
    if (selectionStart) {
        Vec2 p=camera.toScreen(*selectionStart);
        outline({std::min(p.x,mouse.x),std::min(p.y,mouse.y)},
                {std::max(p.x,mouse.x),std::max(p.y,mouse.y)},cyan,false);
    }
}

void Game::drawUnitDebug() const {
    const Unit* focus=nullptr;
    for(const auto& u:units.all()) {
        if(u.removed || !selectedUnits.count(u.id)) continue;
        if(!focus) focus=&u;
        if(u.type==debugType) { focus=&u; break; }
    }
    if(auto hero=units.player(team)) {
        const float x=float(camera.viewportSize().x)-284,y=focus ? 169.f : 8.f;
        fill({x,y},{camera.viewportSize().x-8,y+76},al_map_rgb(28,36,44));
        auto white=al_map_rgb(235,243,249),gold=al_map_rgb(255,216,90);
        al_draw_textf(font.get(),white,x+10,y+9,0,"Player #%llu   Range %.2f  [H]",
                      hero->id,hero->currentWeapon().range);
        for(size_t i=0;i<hero->cooldowns.size();++i) {
            bool active=i==hero->weaponSlot;
            float row=y+26+float(i)*15;
            auto color=active ? gold : white;
            al_draw_textf(font.get(),color,x+10,row,0,"%c %zu  %s",active?'>':' ',i+1,balance::playerWeapons[i].name);
            if(hero->cooldowns[i]>1e-8)
                al_draw_textf(font.get(),color,x+265,row,ALLEGRO_ALIGN_RIGHT,"%.2fs",hero->cooldowns[i]);
            else al_draw_text(font.get(),color,x+265,row,ALLEGRO_ALIGN_RIGHT,"Ready");
        }
    }
    if(!focus) return;
    const Unit& u=*focus;
    const auto& stats=unitStats(u.type);
    const auto& attack=u.currentWeapon();
    const float left=float(camera.viewportSize().x)-284;
    fill({left,8},{camera.viewportSize().x-8,161},al_map_rgb(28,36,44));
    auto white=al_map_rgb(235,243,249);
    auto heading=al_map_rgb(255,216,90);
    auto f=font.get();
    al_draw_textf(f,heading,left+10,18,0,"%s #%llu   (%zu selected)",stats.name,u.id,selectedUnits.size());
    al_draw_textf(f,white,left+10,35,0,"HP %.0f/%.0f   Armor %.1f",u.hp(),u.life.maximum,u.life.armor);
    al_draw_textf(f,white,left+10,50,0,"Damage %.0f   Interval %.2fs",attack.damage,attack.interval);
    al_draw_textf(f,white,left+10,65,0,"Speed %.3f   Now %.3f",stats.speed,std::hypot(u.velocity.x,u.velocity.y));
    al_draw_textf(f,white,left+10,80,0,"Collision %.3f  Sep %.3f",stats.radius,stats.separation);
    al_draw_textf(f,white,left+10,95,0,"Range %.2f   Flow %.2f",attack.range,u.currentFlowRange());
    const char* shape="Single";
    switch(attack.area.kind) {
    case AttackShape::Circle: shape="Circle"; break;
    case AttackShape::Sector: shape="Sector"; break;
    case AttackShape::Line: shape="Line"; break;
    case AttackShape::Single: break;
    }
    al_draw_textf(f,white,left+10,110,0,"Cooldown %.2fs   %s",u.cooldown(),shape);
    const char* mode=u.type==UnitType::Player ? "Player" : u.wander ? "Wander" : "Horde";
    al_draw_textf(f,white,left+10,142,0,"%s   Kill reward %d",mode,u.life.reward);
    const char* state=u.wander ? (u.wander->moveLeft>0 ? "Wandering" : "Resting") : u.enemy.id ? "Engaged" : u.waitSeconds>=0 ? "Waiting" : u.route ? "Active" : "Idle";
    al_draw_textf(f,heading,left+10,127,0,"%s   Queued %zu/%d",state,u.queuedOrders.size(),config::maxQueuedOrders);
}
