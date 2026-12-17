// Standalone replacement for Game::run compiled by SpawnBench.ps1.
#include <cassert>
#include <fstream>
#include <numeric>
void Game::run() {
    const int index=std::atoi(std::getenv("SPAWN_CASE"));
    int counts[]={200,200,400,800,1600,3000,800,200};
    int sides[]={1,1,2,4,8,8,8,1};
    int n=sides[index];
    bool lane=index==7;
    if(lane) for(int x=0;x<96;x++) if(x!=48) map.setTerrain({x,32},Terrain::Blocked);
    auto base=buildings.place(B::Base,{46,46});
    auto fort=buildings.find(base);
    assert(fort);
    fort->life.current=fort->life.maximum=10000000;
    SpawnRequest req;
    req.count=counts[index];
    if(index!=6) req.type=U::NormalZombie;
    for(int i=0;i<n;i++) {
        auto a=spawnConfig::zones[i*8/n].area;
        if(!index) a.width=a.height=12;
        req.areas.push_back(a);
    }
    inside=false;
    showNames=showOccupancy=showBars=showAttacks=overlay=grid=showDetails=false;
    camera.zoom({0,0},.4);
    render();
    Spawner generator(map,units,19);
    double start=al_get_time();
    auto result=generator.spawn(req);
    double spawnMs=1000*(al_get_time()-start);
    assert(result.siege);
    std::ofstream out("spawn-results.csv",std::ios::app);
    auto summary=[&](const char* phase,std::vector<double> times,double fpsMeasured,double rate){
        std::sort(times.begin(),times.end());
        int engaged=0,nearBase=0,orders=0,passed=0;
        for(const auto& u:units.all()){
            if(u.enemy==TargetId{true,base}) ++engaged;
            if(std::hypot(u.position.x-48,u.position.y-48)<7) ++nearBase;
            if(u.route) ++orders;
            if(u.position.y>33) ++passed;
        }
        out<<index<<","<<phase<<","<<req.count<<","<<result.spawned<<","<<spawnMs<<",";
        for(int v:result.perArea)out<<v<<" ";
        out<<","<<times.size()<<","<<std::accumulate(times.begin(),times.end(),0.)/times.size()
           <<","<<times[size_t(std::ceil(.95*times.size()))-1]<<","<<times.back()<<","<<fpsMeasured
           <<","<<rate<<","<<orders<<","<<engaged<<","<<nearBase<<","<<fort->life.maximum-fort->hp()
           <<","<<(lane?passed:0)<<","<<camera.viewportSize().x<<","<<camera.viewportSize().y<<std::endl;
    };
    // Use the live timer and the game's actual queue-empty presentation rule.
    int ticks=0;
    auto sample=[&](const char* phase,double seconds){
        std::vector<double> times;
        al_flush_event_queue(queue.get());
        al_start_timer(timer.get());
        double t0=al_get_time();
        int frames=0;
        while(al_get_time()-t0<seconds) {
            ALLEGRO_EVENT e;
            al_wait_for_event(queue.get(),&e);
            if(e.type==ALLEGRO_EVENT_DISPLAY_CLOSE) std::exit(2);
            if(e.type==ALLEGRO_EVENT_TIMER) {
                double t=al_get_time();
                tick();
                times.push_back((al_get_time()-t)*1000);
                ++ticks;
            }
            if(al_is_event_queue_empty(queue.get())) { render(); ++frames; }
        }
        double duration=al_get_time()-t0;
        al_stop_timer(timer.get());
        summary(phase,times,frames/duration,times.size()/duration);
    };
    sample("march",2);
    while(ticks<1500) {
        tick(); ++ticks;
        if(ticks%120==0) {
            ALLEGRO_EVENT e;
            while(al_get_next_event(queue.get(),&e)) if(e.type==ALLEGRO_EVENT_DISPLAY_CLOSE) std::exit(2);
            render();
        }
    }
    sample("siege",3);
    if(index==7) {
        auto tap=[&](int code) {
            ALLEGRO_EVENT e{};
            e.keyboard.keycode=code;
            e.keyboard.type=ALLEGRO_EVENT_KEY_DOWN; handle(e);
            e.keyboard.type=ALLEGRO_EVENT_KEY_UP; handle(e);
        };
        bool sprites=showSprites, wander=spawnWander;
        tap(ALLEGRO_KEY_ENTER);
        for(int k:{ALLEGRO_KEY_M,ALLEGRO_KEY_B,ALLEGRO_KEY_F,ALLEGRO_KEY_A,ALLEGRO_KEY_V}) tap(k);
        assert(typing && input=="mbfav" && !buildMenu && !attackClick && !quickBuild &&
               sprites==showSprites && wander==spawnWander);
        tap(ALLEGRO_KEY_ESCAPE);
        assert(running && !typing);
        tap(ALLEGRO_KEY_ENTER);
        for(char c:std::string("spawn fast 10 s")) tap(c==' '?ALLEGRO_KEY_SPACE:
            c<='9'?ALLEGRO_KEY_0+c-'0':ALLEGRO_KEY_A+c-'a');
        assert(input=="spawn fast 10 s");
        tap(ALLEGRO_KEY_ENTER);
        assert(!typing && units.all().size()==210 && spawnMessage.find("10 / 10")!=std::string::npos);
        render();
        std::cout<<"Console passed"<<std::endl;
    }
    std::cout<<"case "<<index<<" complete"<<std::endl;
}
