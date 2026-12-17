// Game::run replacement for the batch benchmark. All times in simulation ticks
// except measured wall-clock FPS and execution times.
#include <allegro5/allegro_image.h>
#include <cassert>
#include <fstream>
#include <numeric>
#include <map>
static std::string snapshot;
static double jobMs=0;
void Game::run() {
    int index=std::atoi(std::getenv("SPAWN_CASE"));
    const char* commands[]={
        "spawn normal 400 N",
        "spawn normal 400 N batch 40 interval .5",
        "spawn normal 400 N batch 20 interval .25",
        "spawn normal 400 N batch 8 interval .1",
        "spawn mixed 800 all batch 8 interval .1",
        "spawn normal 400 N batch 8 interval .1",
        "spawn mixed 800 N batch 8 interval .1",
        "spawn normal 400 N batch 8 interval .1"
    };
    inside=false;
    showNames=showOccupancy=showBars=showAttacks=overlay=grid=showDetails=false;
    auto base=buildings.place(B::Base,{46,46});
    auto fort=buildings.find(base);
    assert(fort);
    fort->life.current=fort->life.maximum=10000000;
    spawnJobs.clear();
    if(index==7) camera.drag({576,0});
    else camera.zoom({0,0},.4);
    render();
    auto req=*parseSpawn(commands[index],{});
    auto other=*parseSpawn("spawn fast 200 N batch 10 interval .25",{});
    std::ofstream out("batch.csv",std::ios::app);
    std::ofstream events("batch-events.csv",std::ios::app);
    int tickNo=0,done=-1,peak=0,nearBase=0,passed=0,frame=0;
    std::map<const Route*,std::uint64_t> fields;
    double maxTick=0,first=0,maxLater=0;
    auto count=[&](){
        int local=0;
        nearBase=passed=0;
        for(auto& u:units.all()){
            if(u.route) fields[u.route.get()]=u.route->generation;
            if(u.position.y<=17 && std::abs(u.position.x-48)<=8) ++local;
            if(u.position.y>17) ++passed;
            if(std::hypot(u.position.x-48,u.position.y-48)<7) ++nearBase;
        }
        peak=std::max(peak,local);
        return local;
    };
    double t0=al_get_time();
    if(index!=7) al_start_timer(timer.get());
    auto p=spawnJobs.start(req);
    if(index==5) spawnJobs.start(other);
    first=1000*(al_get_time()-t0);
    reportSpawn(p);
    if(!spawnJobs.active()) done=0;
    events<<index<<",0,"<<units.all().size()<<","<<first<<","<<count()<<","<<fields.size()<<","<<spawnJobs.pending()<<std::endl;
    auto step=[&](){
        ++tickNo;
        auto before=units.all().size();
        double t=al_get_time();
        tick();
        maxTick=std::max(maxTick,(al_get_time()-t)*1000);
        if(done<0 && !spawnJobs.active()) done=tickNo;
        if(units.all().size()!=before || done==tickNo) {
            maxLater=std::max(maxLater,jobMs);
            events<<index<<","<<tickNo<<","<<units.all().size()<<","<<jobMs<<","<<count()<<","<<fields.size()<<","<<spawnJobs.pending()<<std::endl;
        }
    };
    if(index==7) {
        for(int n:{0,60,180,300,600}) {
            while(tickNo<n) step();
            snapshot="batch-"+std::to_string(n)+".png";
            render();
            snapshot.clear();
        }
        auto tap=[&](int key) {
            ALLEGRO_EVENT e{};
            e.keyboard.keycode=key;
            e.keyboard.type=ALLEGRO_EVENT_KEY_DOWN; handle(e);
            e.keyboard.type=ALLEGRO_EVENT_KEY_UP; handle(e);
        };
        auto submit=[&](std::string text){
            tap(ALLEGRO_KEY_ENTER);
            for(char c:text) tap(c==' '?ALLEGRO_KEY_SPACE:c=='.'?ALLEGRO_KEY_FULLSTOP:
                c<='9'?ALLEGRO_KEY_0+c-'0':ALLEGRO_KEY_A+c-'a');
            assert(typing && input==text && !buildMenu && !quickBuild && !attackClick);
            tap(ALLEGRO_KEY_ENTER);
        };
        submit("spawn normal 5 s batch 2 interval 0.1");
        submit("spawn fast 3 s batch 1 interval 0.25");
        assert(spawnJobs.active()==2 && spawnJobs.pending()==5 && units.all().size()==403);
        tap(ALLEGRO_KEY_ENTER);
        for(int i=0;i<30;++i) tick();
        assert(typing && !spawnJobs.active() && units.all().size()==408);
        tap(ALLEGRO_KEY_ESCAPE);
        assert(!typing && running && !spawnWander && showSprites);
        std::cout<<"Console and simultaneous batches passed"<<std::endl;
        return;
    }
    while(tickNo<720) {
        ALLEGRO_EVENT e;
        al_wait_for_event(queue.get(),&e);
        if(e.type==ALLEGRO_EVENT_DISPLAY_CLOSE) std::exit(2);
        if(e.type==ALLEGRO_EVENT_TIMER) step();
        if(al_is_event_queue_empty(queue.get())) { render(); ++frame; }
    }
    al_stop_timer(timer.get());
    double fpsLive=frame/(al_get_time()-t0);
    int at12=count(),past12=passed;
    double maxLive=maxTick;
    while(tickNo<1920) {
        step();
        if(tickNo%120==0) {
            ALLEGRO_EVENT e;
            while(al_get_next_event(queue.get(),&e)) if(e.type==ALLEGRO_EVENT_DISPLAY_CLOSE) std::exit(2);
            render();
        }
    }
    count();
    int builds=0;
    for(auto& f:fields) builds+=int(f.second);
    out<<index<<","<<units.all().size()<<","<<done/60.<<","<<first<<","<<maxLater<<","<<maxLive<<","<<maxTick
       <<","<<fpsLive<<","<<peak<<","<<at12<<","<<past12<<","<<nearBase<<","<<fields.size()<<","<<builds
       <<","<<fort->life.maximum-fort->hp()<<std::endl;
    std::cout<<"Case "<<index<<" complete"<<std::endl;
}
