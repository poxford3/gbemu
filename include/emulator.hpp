#include <nfd.h>
#include <memory>
#include <SDL2/SDL.h>
#include <SDL2/SDL_image.h>
#include "imgui.h"
#include "imgui_impl_sdl2.h"
#include "imgui_impl_sdlrenderer2.h"
#include "apu/audio.hpp"
#include "gameboy.hpp"
#include "utils/file.hpp"
#include "utils/palette.hpp"

#ifndef EMULATOR_HPP
#define EMULATOR_HPP

class Emulator {
    public:
        Emulator();
        ~Emulator();
        void initGraphics();
        void run();
        const char* emulatorTitle = "gbemu";
        FileHandler fileHandler;
        FileHandler getFileFromUser();
        private:
        bool running;
        bool paused;
        bool showDebugMenu;
        int volume = 50; // used to control overall volume
        bool showTileData;
        bool doShowRamContents;
        int emulatorScreenWidth = 300;
        int emulatorScreenHeight = 150;
        const int TARGET_FPS = 60;
        const int FRAME_DELAY = 1000 / TARGET_FPS;
        SDL_Window* window;
        SDL_Renderer* renderer;
        SDL_Texture* gbTexture;
        SDL_Texture* tileDataTexture;
        SDL_Renderer* GetRenderer();
        AudioPlayer audio;
        std::optional<Gameboy> gameboy;

        void handleInput(SDL_Event &event);
        void handleGameboy();
        void createGameboyTextures();
        void renderMenuBar();
        void showRamContents();
        void saveGame();
        void loadSave();

};

#endif