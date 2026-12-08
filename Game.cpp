#include "Game.hpp"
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

const char* toolNames[] = {"1x1","2x2","3x3","4x4","Gate","Trap","Select","Terrain","baseunit1","baseunit2","baseunit3"};

int toolAt(Vec2 p) {
    if (p.x < panelX || p.y < panelY) return -1;
    int col = int(p.x-panelX)/buttonW, row = int(p.y-panelY)/buttonH;
    int index = row*3+col;
    return col<3 && index<static_cast<int>(sizeof(toolNames)/sizeof(toolNames[0])) ? index : -1;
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

Game::Game() : camera({config::width,config::height},{double(map.width()),double(map.height())}) {
    display.reset(al_create_display(config::width,config::height));
    if (!display) throw std::runtime_error("Cannot create Allegro display");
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
}

void Game::run() {
    render();
    al_start_timer(timer.get());
    while (running) {
        ALLEGRO_EVENT event;
        al_wait_for_event(queue.get(), &event);
        handle(event);
        if (running && al_is_event_queue_empty(queue.get())) render();
    }
    al_stop_timer(timer.get());
}

void Game::releaseInput() {
    dragging = false;
    selectionStart.reset();
    keys.fill(false);
    inside = false;
    brush.reset();
    lastCell.reset();
}

void Game::handle(const ALLEGRO_EVENT& e) {
    switch (e.type) {
    case ALLEGRO_EVENT_DISPLAY_CLOSE: running = false; return;
    case ALLEGRO_EVENT_DISPLAY_SWITCH_OUT: focused = false; releaseInput(); return;
    case ALLEGRO_EVENT_DISPLAY_SWITCH_IN: focused = true; return;
    case ALLEGRO_EVENT_MOUSE_LEAVE_DISPLAY:
        inside = false; selectionStart.reset(); dragging = false; brush.reset(); lastCell.reset(); return;
    }
    if (e.type == ALLEGRO_EVENT_TIMER) { tick(); return; }
    if (!focused) return;
    switch (e.type) {
    case ALLEGRO_EVENT_KEY_DOWN:
        keys.at(e.keyboard.keycode) = true;
        switch (e.keyboard.keycode) {
        case ALLEGRO_KEY_ESCAPE: running = false; break;
        case ALLEGRO_KEY_Q: showNames = !showNames; break;
        case ALLEGRO_KEY_W: showOccupancy = !showOccupancy; break;
        case ALLEGRO_KEY_R: if (!dragging && selected) rejected=!units.toggleGate(selected); break;
        case ALLEGRO_KEY_T: if (!dragging) for (auto id:selectedUnits) units.stop(id); break;
        case ALLEGRO_KEY_Y: showBodies=!showBodies; break;
        case ALLEGRO_KEY_U: showRadii=!showRadii; break;
        case ALLEGRO_KEY_OPENBRACE:
            debugType=static_cast<UnitType>((static_cast<int>(debugType)+1)%3);
            break;
        case ALLEGRO_KEY_P: showFlow=!showFlow; break;
        case ALLEGRO_KEY_I: showGoals=!showGoals; break;
        case ALLEGRO_KEY_DELETE:
            if (!dragging) {
                buildings.remove(selected);
                for (auto id:selectedUnits) units.remove(id);
                selectedUnits.clear();
            }
            break;
        case gridKey: grid = !grid; break;
        case overlayKey: overlay = !overlay; break;
        case exportKey: map.write(std::cout); std::cout.flush(); break;
        }
        break;
    case ALLEGRO_EVENT_KEY_UP: keys.at(e.keyboard.keycode) = false; break;

    case ALLEGRO_EVENT_MOUSE_ENTER_DISPLAY:
    case ALLEGRO_EVENT_MOUSE_AXES:
    case ALLEGRO_EVENT_MOUSE_BUTTON_DOWN:
    case ALLEGRO_EVENT_MOUSE_BUTTON_UP:
        mouse = {double(e.mouse.x),double(e.mouse.y)};
        inside = mouse.x >= 0 && mouse.y >= 0 && mouse.x < config::width && mouse.y < config::height;
        if (!inside) { selectionStart.reset(); dragging = false; brush.reset(); lastCell.reset(); break; }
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
        int button = toolAt(mouse);
        if (button >= 0) {
            selectionStart.reset();
            brush.reset();
            lastCell.reset();
            if (e.type == ALLEGRO_EVENT_MOUSE_BUTTON_DOWN && e.mouse.button == blockButton) {
                tool = button;
                selectedUnits.clear();
                selected = 0;
                rejected = false;
            }
            break;
        }
        if (selectionStart && e.type==ALLEGRO_EVENT_MOUSE_BUTTON_UP && e.mouse.button==blockButton) {
            finishSelection();
            break;
        }
        if (e.type == ALLEGRO_EVENT_MOUSE_BUTTON_DOWN && tool != terrainTool) {
            Cell cell = Map::worldToCell(camera.toWorld(mouse));
            if (e.mouse.button == clearButton && tool==selectTool) {
                rejected=!units.moveGroup(selectedUnits,camera.toWorld(mouse));
            } else if (e.mouse.button == clearButton) {
                tool = selectTool;
                rejected = false;
            } else if (e.mouse.button == blockButton) {
                if (tool == selectTool) {
                    selectionStart=camera.toWorld(mouse);
                } else if (tool>terrainTool) {
                    rejected=!units.spawn(static_cast<UnitType>(tool-terrainTool-1),camera.toWorld(mouse));
                } else {
                    rejected = !units.place(static_cast<BuildingType>(tool),cell);
                }
            }
            break;
        }
        if (e.type == ALLEGRO_EVENT_MOUSE_AXES && e.mouse.dz) {
            camera.zoom(mouse,std::pow(config::zoomStep,e.mouse.dz));
            lastCell.reset();
        }
        if (e.type == ALLEGRO_EVENT_MOUSE_BUTTON_DOWN) {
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
    buildings.update(1.0/config::hz);
    units.update(1.0/config::hz);
    units.cleanup();
    buildings.cleanup();
    if (selected && !buildings.find(selected)) selected = 0;
    if (!focused || dragging || selectionStart) return;
    Vec2 dir{double(keys[ALLEGRO_KEY_RIGHT]-keys[ALLEGRO_KEY_LEFT]),
             double(keys[ALLEGRO_KEY_DOWN]-keys[ALLEGRO_KEY_UP])};
    if (inside && toolAt(mouse)<0) {
        dir.x += (mouse.x >= config::width-config::edgePixels) - (mouse.x < config::edgePixels);
        dir.y += (mouse.y >= config::height-config::edgePixels) - (mouse.y < config::edgePixels);
    }
    camera.move({std::clamp(dir.x,-1.,1.), std::clamp(dir.y,-1.,1.)},1.0/config::hz);
    paint();
}

void Game::paint() {
    if (tool != terrainTool || !brush || !inside || toolAt(mouse)>=0) return;
    Cell cell = Map::worldToCell(camera.toWorld(mouse));
    if (!map.isInside(cell)) { lastCell.reset(); return; }
    rejected=false;
    map.visitLine(lastCell.value_or(cell),cell,[&](Cell c) { if (!units.paint(c,*brush)) rejected=true; });
    lastCell = cell;
}

void Game::render() {
    const auto ground = al_map_rgb(55,141,87), blocked = al_map_rgb(184,71,65);
    const auto line = al_map_rgb(38,54,51);
    al_clear_to_color(al_map_rgb(22,27,29));
    Vec2 a = camera.toScreen({0,0});
    Vec2 b = camera.toScreen({double(map.width()),double(map.height())});
    // A future background bitmap uses this same destination rectangle.
    fill(a,b,ground);
    if (overlay) {
        for (int y=0; y<map.height(); ++y) {
            for (int x=0; x<map.width(); ++x) {
                if (!map.isWalkable({x,y}))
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
    int count = drawBuildings();
    if (showFlow) drawFlow();
    drawUnits();
    drawTools();
    ++frameCount;
    double now = al_get_time();
    if (now - sampleStart >= 0.5) {
        fps = int(frameCount / (now-sampleStart)+0.5);
        frameCount = 0;
        sampleStart = now;
    }
    std::ostringstream label;
    label << "Last Fortress | " << toolNames[tool] << " | " << count << " buildings | " << units.all().size() << " units (" << selectedUnits.size() << " selected) | " << fps << " FPS";
    if (const Building* item = buildings.find(selected)) {
        label << " | selected #" << selected << " " << toolNames[static_cast<int>(item->type())]
              << " | " << item->footprint().size() << "x" << item->footprint().size()
              << (item->blocksMovement() ? " blocking" : " passable");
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
        const auto& nav=units.navigation(debugType);
        label << " | Flow " << unitStats(debugType).name << " " << config::navSpacing << " / " << nav.walkable.size() << " nodes"
              << std::fixed << std::setprecision(1) << " | grid " << nav.buildMs
              << " ms / field " << units.activeFlow(debugType).buildMs << " ms";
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
    al_flip_display();
}

int Game::drawBuildings() const {
    // Occupancy is drawn above passability. Text is drawn last within each footprint.
    const auto white = al_map_rgb(255,255,255);
    int count = 0;
    buildings.forEachAlive([&](const Building& building) {
        ++count;
        auto& area = building.footprint();
        Cell start = area.anchor();
        Vec2 tl = camera.toScreen({double(start.x),double(start.y)});
        Vec2 br = camera.toScreen({double(start.x+area.size()),double(start.y+area.size())});
        if (br.x<=0 || br.y<=0 || tl.x>=config::width || tl.y>=config::height) return;
        if (showOccupancy) fill(tl,br,al_map_rgb(104,109,117));
        if (showNames) {
            const char* name = toolNames[static_cast<int>(building.type())];
            if (building.type()==BuildingType::Gate) name = building.blocksMovement() ? "Shut" : "Open";
            // At distant zoom a single glyph fits inside even a one-cell footprint.
            char glyph[] = {name[0],0};
            if (al_get_text_width(font.get(),name)>br.x-tl.x) name = glyph;
            al_draw_text(font.get(),white,float((tl.x+br.x)/2),float((tl.y+br.y-8)/2),ALLEGRO_ALIGN_CENTER,name);
        }
        if (selected==building.id()) outline(tl,br,al_map_rgb(255,222,98),false);
    });
    return count;
}

void Game::drawTools() const {
    const auto white = al_map_rgb(255,255,255);
    if (inside && !dragging && tool<selectTool && toolAt(mouse)<0) {
        Cell anchor = Map::worldToCell(camera.toWorld(mouse));
        if (map.isInside(anchor)) {
            auto type = static_cast<BuildingType>(tool);
            int side = buildingTemplate(type).size;
            auto color = units.canPlace(type,anchor) ? al_map_rgb(184,255,173) : al_map_rgb(255,85,80);
            outline(camera.toScreen({double(anchor.x),double(anchor.y)}),
                    camera.toScreen({double(anchor.x+side),double(anchor.y+side)}),color,true);
        }
    }
    for (int i=0; i<static_cast<int>(sizeof(toolNames)/sizeof(toolNames[0])); ++i) {
        int x=panelX+i%3*buttonW, y=panelY+i/3*buttonH;
        fill({double(x),double(y)},{double(x+buttonW-1),double(y+buttonH-1)},
             i==tool ? al_map_rgb(42,93,141) : al_map_rgb(33,40,48));
        al_draw_text(font.get(),white,float(x+buttonW/2),float(y+8),ALLEGRO_ALIGN_CENTER,toolNames[i]);
    }
}

void Game::finishSelection() {
    Vec2 a=*selectionStart, b=camera.toWorld(mouse);
    selectionStart.reset();
    selectedUnits.clear();
    selected=0;
    Vec2 px=camera.toScreen(a);
    bool box=std::hypot(mouse.x-px.x,mouse.y-px.y)>4;
    double nearest=1e30;
    for (const auto& unit:units.all()) {
        if (unit.removed) continue;
        double r=unitStats(unit.type).radius;
        if (box) {
            double x=std::clamp(unit.position.x,std::min(a.x,b.x),std::max(a.x,b.x));
            double y=std::clamp(unit.position.y,std::min(a.y,b.y),std::max(a.y,b.y));
            if (std::hypot(x-unit.position.x,y-unit.position.y)<=r) selectedUnits.insert(unit.id);
        } else if (!keys[ALLEGRO_KEY_ALT] && !keys[ALLEGRO_KEY_ALTGR]) {
            double d=std::hypot(b.x-unit.position.x,b.y-unit.position.y);
            if (d<=r && d<nearest) { selectedUnits={unit.id}; nearest=d; }
        }
    }
    if (!box && selectedUnits.empty()) {
        auto id=map.buildingAt(Map::worldToCell(b));
        if (buildings.find(id)) selected=id;
    }
}

void Game::drawFlow() const {
    const auto& navigation=units.navigation(debugType);
    const auto& field=units.activeFlow(debugType);
    if (!field.goal || navigation.revision!=map.walkRevision()) return;
    const auto arrows=al_map_rgb(114,238,245);
    double step=camera.toScreen({config::navSpacing,0}).x-camera.toScreen({0,0}).x;
    int stride=std::max(1,int(std::ceil(14/step)));
    for (int y=0;y<navigation.rows;y+=stride) for (int x=0;x<navigation.columns;x+=stride) {
        int i=navigation.index(x,y);
        Vec2 p=camera.toScreen(navigation.point(i));
        if(p.x<0 || p.x>=config::width || p.y<0 || p.y>=config::height) continue;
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
    Vec2 target=camera.toScreen(*field.goal);
    al_draw_circle(float(target.x),float(target.y),7,al_map_rgb(255,219,90),2);
}

void Game::drawUnits() const {
    const auto gold=al_map_rgb(255,216,90), cyan=al_map_rgb(120,230,248);
    const double scale=camera.toScreen({1,0}).x-camera.toScreen({0,0}).x;
    for (const auto& u:units.all()) {
        if (u.removed) continue;
        auto& stats=unitStats(u.type);
        Vec2 p=camera.toScreen(u.position);
        float x=float(p.x),y=float(p.y),r=float(stats.radius*scale);
        if (showBodies) {
            al_draw_filled_circle(x,y,r,al_map_rgb(42,86,152));
            al_draw_line(x,y,x+float(u.facing.x)*r,y+float(u.facing.y)*r,cyan,2);
        }
        if (showRadii) {
            al_draw_circle(x,y,r,cyan,1);
            al_draw_circle(x,y,float(stats.separation*scale),al_map_rgb(226,130,212),1);
        }
        if (showGoals && u.target) {
            Vec2 goal=camera.toScreen(*u.target);
            al_draw_line(x,y,float(goal.x),float(goal.y),gold,1);
            al_draw_circle(float(goal.x),float(goal.y),3,gold,1);
        }
        if (selectedUnits.count(u.id)) al_draw_circle(x,y,r+2,gold,2);
        if (showNames) al_draw_textf(font.get(),cyan,x,y-r-10,ALLEGRO_ALIGN_CENTER,
                                    "%s #%llu",stats.name,static_cast<unsigned long long>(u.id));
    }
    if (selectionStart) {
        Vec2 p=camera.toScreen(*selectionStart);
        outline({std::min(p.x,mouse.x),std::min(p.y,mouse.y)},
                {std::max(p.x,mouse.x),std::max(p.y,mouse.y)},cyan,false);
    }
}
