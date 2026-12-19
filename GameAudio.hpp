#pragma once
#include "MediaAsset.hpp"
#include "SoundCue.hpp"
#include <allegro5/allegro_audio.h>
#include <allegro5/allegro_acodec.h>
#include <array>
#include <memory>
#include <iostream>
class GameAudio {
    struct Destroy { void operator()(ALLEGRO_SAMPLE* p) const { if(p) al_destroy_sample(p); } };
    struct DestroyStream { void operator()(ALLEGRO_AUDIO_STREAM* p) const { if(p) al_destroy_audio_stream(p); } };
    using Sample=std::unique_ptr<ALLEGRO_SAMPLE,Destroy>;
    struct Clip { const char* name; float gain; double gap; };
    static constexpr std::size_t count=static_cast<std::size_t>(SoundCue::Count);
    inline static constexpr std::array<Clip,count> clips={{
        {"zombie_death_01.wav",.35f,.10},
        {"shop_buy.wav",.55f,.08},{"build_wall.wav",.55f,.08},{"build_tower.wav",.60f,.10},
        {"hero_machinegun.wav",.30f,.07},{"hero_sniper.wav",.57f,.10},{"hero_shotgun.wav",.52f,.10},
        {"card_beam.wav",.65f,.12},{"card_multishot.wav",.60f,.08},{"card_pierce.wav",.62f,.08},
        {"card_explosion.wav",.65f,.12},{"card_ricochet.wav",.58f,.12},{"card_ring.wav",.64f,.12},
        {"card_wave.wav",.65f,.12},{"card_burn.wav",.55f,.12},{"skill_pulse.wav",.62f,.12},
        {"skill_mortar.wav",.65f,.12},{"skill_lightning.wav",.62f,.12},{"card_draw.wav",.60f,.10},{"horde_warning.wav",.68f,.20}
    }};
    std::array<Sample,count> sounds{};
    std::array<Sample,2> alternateDeaths{};
    std::array<double,count> last{};
    std::unique_ptr<ALLEGRO_AUDIO_STREAM,DestroyStream> music;
    std::size_t deathVariant=0;
    bool available=false;
public:
    ~GameAudio() {
        stopMusic();
        if(available) al_stop_samples(); // Stop playback before destroying samples.
    }
    void load() {
        if(!al_is_audio_installed() || !al_get_default_mixer()) return;
        available=true;
        last.fill(-1000);
        for(std::size_t i=0;i<count;++i) {
            sounds[i].reset(loadMediaAsset(std::string("Audio/SFX/")+clips[i].name,al_load_sample));
            if(!sounds[i]) std::cerr<<"Sound missing: "<<clips[i].name<<"\n";
        }
        alternateDeaths[0].reset(loadMediaAsset("Audio/SFX/zombie_death_02.wav",al_load_sample));
        alternateDeaths[1].reset(loadMediaAsset("Audio/SFX/zombie_death_03.wav",al_load_sample));
        auto loader=[](const char* path){return al_load_audio_stream(path,4,2048);};
        music.reset(loadMediaAsset("Audio/BGM/fortress_survival_loop.ogg",loader));
        if(!music) music.reset(loadMediaAsset("Audio/BGM/fortress_survival_loop.wav",loader));
        if(music) {
            al_set_audio_stream_playing(music.get(),false);
            al_set_audio_stream_playmode(music.get(),ALLEGRO_PLAYMODE_LOOP);
            al_set_audio_stream_gain(music.get(),.55f);
            if(!al_attach_audio_stream_to_mixer(music.get(),al_get_default_mixer())) music.reset();
            else al_set_audio_stream_playing(music.get(),false);
        }
        if(!music) std::cerr<<"BGM unavailable\n";
    }
    void startMusic() {
        if(music) al_set_audio_stream_playing(music.get(),true);
    }
    void stopMusic() {
        if(music) al_set_audio_stream_playing(music.get(),false);
    }
    void play(SoundCue cue) {
        const auto i=static_cast<std::size_t>(cue);
        if(!available || i>=count) return;
        const double now=al_get_time();
        if(now-last[i]<clips[i].gap) return;
        auto* sample=sounds[i].get();
        if(cue==SoundCue::ZombieDeath) {
            auto variation=deathVariant++%3;
            if(variation && alternateDeaths[variation-1]) sample=alternateDeaths[variation-1].get();
        }
        if(sample && al_play_sample(sample,clips[i].gain,0,1,ALLEGRO_PLAYMODE_ONCE,nullptr)) last[i]=now;
    }
};
