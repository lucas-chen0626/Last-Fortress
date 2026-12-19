#pragma once
#include <allegro5/allegro.h>
#include <string>
// First look beside the executable; then the project/parent working directory.
template<class Loader>
auto loadMediaAsset(const std::string& file,Loader load) -> decltype(load(file.c_str())) {
    if(auto* path=al_get_standard_path(ALLEGRO_RESOURCES_PATH)) {
        std::string root=al_path_cstr(path,ALLEGRO_NATIVE_PATH_SEP);
        al_destroy_path(path);
        if(!root.empty() && root.back()!='/' && root.back()!='\\') root+='/';
        if(auto* asset=load((root+"assets/"+file).c_str())) return asset;
    }
    if(auto* asset=load(("assets/"+file).c_str())) return asset;
    return load(("../assets/"+file).c_str());
}
