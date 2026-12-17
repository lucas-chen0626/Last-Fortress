#include "Game.hpp"
#include <allegro5/allegro_primitives.h>
#include <iostream>
#include <stdexcept>

#include <string_view>

int main(int argc,char** argv) {
    if (!al_init()) { std::cerr << "Cannot initialize Allegro\n"; return 1; }
    int status = 0;
    try {
        if (!al_init_primitives_addon()) throw std::runtime_error("Cannot initialize primitives");
        if (!al_init_font_addon()) throw std::runtime_error("Cannot initialize font addon");
        if (!al_install_keyboard()) throw std::runtime_error("Cannot install keyboard");
        if (!al_install_mouse()) throw std::runtime_error("Cannot install mouse");
        std::optional<Game::Mode> mode=argc>1 && std::string_view(argv[1])=="--sandbox"
            ? Game::Mode::Sandbox : Game::Mode::Survival;
        while(mode) {
            Game game(*mode);
            game.run();
            mode=game.restart();
        }
    } catch (const std::exception& e) {
        std::cerr << e.what() << '\n';
        status = 1;
    }
    al_uninstall_system();
    return status;
}
