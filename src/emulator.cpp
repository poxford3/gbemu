#include "emulator.hpp"

Emulator::Emulator() {
    window = nullptr;
    renderer = nullptr;
    gbTexture = nullptr;

    initGraphics();
    if (SDL_Init(SDL_INIT_AUDIO) < 0) {
        printf("sdl error %s\n", SDL_GetError());
        SDL_Log("%s\n", SDL_GetError());
    } else {
        audio.init();
    }
}


Emulator::~Emulator() {

    saveGame(); // save game whenever user closes game
  
    SDL_DestroyTexture(gbTexture);
    SDL_DestroyRenderer(renderer);
    SDL_DestroyWindow(window);
    gbTexture = NULL;
    window = NULL;
    renderer = NULL;

    ImGui_ImplSDLRenderer2_Shutdown();
    ImGui_ImplSDL2_Shutdown();
    ImGui::DestroyContext();

    SDL_Quit();
}


void Emulator::initGraphics() {

    if (SDL_Init(SDL_INIT_VIDEO) < 0) {
        printf("SDL could not be intiialized, SDL error: %s\n", SDL_GetError());
    }

    window = SDL_CreateWindow(emulatorTitle,
                    SDL_WINDOWPOS_CENTERED,
                    SDL_WINDOWPOS_CENTERED,
                    emulatorScreenWidth,
                    emulatorScreenHeight,
                    SDL_WINDOW_SHOWN);

    SDL_SetHint (SDL_HINT_RENDER_SCALE_QUALITY, 0); //todo verify if this is needed

    if (window == NULL) {
        printf("error initializing window. SDL error: %s\n", SDL_GetError());
    }

    // renderer = SDL_CreateRenderer(window, -1, SDL_RENDERER_ACCELERATED | SDL_RENDERER_PRESENTVSYNC); // vsync (needs research)
    renderer = SDL_CreateRenderer(window, -1, SDL_RENDERER_ACCELERATED);

    if (renderer == NULL) {
        printf("error initializing renderer. SDL error: %s\n", SDL_GetError());
    }

    // Dear ImGui
    IMGUI_CHECKVERSION();
    ImGui::CreateContext();
    ImGui_ImplSDL2_InitForSDLRenderer(window, renderer);
    ImGui_ImplSDLRenderer2_Init(renderer);

    running = true;
}


SDL_Renderer* Emulator::GetRenderer() {
    return renderer;
}


void Emulator::createGameboyTextures() {
    if (gameboy.has_value()) {
        gbTexture = SDL_CreateTexture(
                            renderer,
                            SDL_PIXELFORMAT_RGB24,
                            SDL_TEXTUREACCESS_STREAMING,
                            gameboy->ppu.GAMEBOY_WIDTH,
                            gameboy->ppu.GAMEBOY_HEIGHT
                        );

        if (gbTexture == NULL) {
            printf("error initializing texture, SDL error %s\n", SDL_GetError());
        }

        tileDataTexture = SDL_CreateTexture(
                            renderer,
                            SDL_PIXELFORMAT_RGB24,
                            SDL_TEXTUREACCESS_STREAMING,
                            gameboy->ppu.TILEDATA_WIDTH,
                            gameboy->ppu.TILEDATA_HEIGHT
                        );

        if (tileDataTexture == NULL) {
            printf("error initializing texture, SDL error %s\n", SDL_GetError());
        }
    }
    SDL_SetWindowSize(window, gameboy->ppu.EMULATOR_SCREEN_WIDTH(), gameboy->ppu.EMULATOR_SCREEN_HEIGHT());
}


Uint64 freq = SDL_GetPerformanceFrequency(); 
void Emulator::run() {
    while (running) {

        uint frameStart = SDL_GetTicks();
        Uint64 start = SDL_GetPerformanceCounter();


        // imgui menu section
        ImGui_ImplSDLRenderer2_NewFrame();
        ImGui_ImplSDL2_NewFrame();
        ImGui::NewFrame();

        // UI
        renderMenuBar();
        ImGui::Render();

        // events
        SDL_Event event;
    
        while (SDL_PollEvent(&event) != 0) {
            ImGui_ImplSDL2_ProcessEvent(&event);
            handleInput(event);
        }
        SDL_SetRenderDrawColor(renderer, 0, 0, 0, 255);
        SDL_RenderClear(renderer);


        // gameboy rendering
        if (gameboy.has_value()) handleGameboy();

        // Draw ImGui
        ImGui_ImplSDLRenderer2_RenderDrawData(ImGui::GetDrawData(), renderer);

        SDL_RenderPresent(renderer);

        // check how quickly a frame ran, set title to FPS
        Uint64 end = SDL_GetPerformanceCounter();
        float elapsed = (end - start) / (float)freq;

        if (elapsed > 0.0f) {
            float fps = 1.0f / elapsed;

            if (gameboy.has_value()) {
                std::string title = gameboy->mmu.title + " " + std::to_string(fps);
                SDL_SetWindowTitle(window, title.c_str());
            }
        }

        // check if frame ran too fast
        uint frameTime = SDL_GetTicks() - frameStart;
        if (frameTime < FRAME_DELAY) {
            SDL_Delay(FRAME_DELAY - frameTime);
        }
    }
}


void Emulator::showRamContents() {
    if (ImGui::Begin("RAM Viewer")) {
        // address input to jump to a location
        // static int jumpAddr = 0;
        // ImGui::InputInt("Address", &jumpAddr, 1, 16, ImGuiInputTextFlags_CharsHexadecimal);
        
        ImGui::BeginChild("##ram", ImVec2(0, 0), false, ImGuiWindowFlags_HorizontalScrollbar);
        
        // print 16 bytes per row
        for (int addr = 0; addr < 0x10000; addr += 16) {
            // address column
            ImGui::Text("%04X: ", addr);
            ImGui::SameLine();
            
            // hex columns
            for (int i = 0; i < 16; i++) {
                Byte val = gameboy->mmu.readByte(addr + i);
                ImGui::Text("%02X", val);
                ImGui::SameLine();
            }
            
            // ascii column
            ImGui::Text(" | ");
            ImGui::SameLine();
            for (int i = 0; i < 16; i++) {
                Byte val = gameboy->mmu.readByte(addr + i);
                char c = (val >= 32 && val < 127) ? val : '.';
                ImGui::Text("%c", c);
                ImGui::SameLine();
            }
            ImGui::NewLine();
        }
        
        ImGui::EndChild();
    }
    ImGui::End();
}


void Emulator::handleGameboy() {
    if (!paused) {
        gameboy->runFrame();
        gameboy->ppu.loadTileData(gameboy->mmu);
    }

    // set window title from the rom data
    // SDL_SetWindowTitle(window, gameboy->mmu.title.c_str());

    uint gameboyWidth = gameboy->ppu.EMULATOR_SCREEN_WIDTH();
    uint gameboyHeight = gameboy->ppu.EMULATOR_SCREEN_HEIGHT();
    ImVec2 menuSize = ImGui::GetMainViewport()->WorkPos;

    if (showTileData) {
        int newWindowWidth = gameboy->ppu.EMULATOR_SCREEN_WIDTH() + gameboy->ppu.EMULATOR_TILEDATA_WIDTH();
        int newWindowHeight = gameboy->ppu.EMULATOR_TILEDATA_HEIGHT() + menuSize.y;
        SDL_SetWindowSize(window, newWindowWidth, newWindowHeight);

        // section off the tile data from the screen
        SDL_Rect separatorV = {static_cast<int>(gameboyWidth), 0, 1, static_cast<int>(gameboyHeight + menuSize.y)};
        SDL_SetRenderDrawColor(renderer, 255, 0, 255, 255);
        SDL_RenderFillRect(renderer, &separatorV);

        SDL_Rect tileDataSection = {static_cast<int>(gameboyWidth + 1), static_cast<int>(menuSize.y), static_cast<int>(gameboy->ppu.EMULATOR_TILEDATA_WIDTH()), static_cast<int>(gameboy->ppu.EMULATOR_TILEDATA_HEIGHT())};
        SDL_UpdateTexture(tileDataTexture, NULL, gameboy->ppu.tileData.data(), gameboy->ppu.TILEDATA_WIDTH * 3);
        SDL_RenderCopy(renderer, tileDataTexture, NULL, &tileDataSection);
    } else {
        SDL_SetWindowSize(window, gameboy->ppu.EMULATOR_SCREEN_WIDTH(), gameboy->ppu.EMULATOR_SCREEN_HEIGHT() + menuSize.y);
    }

    SDL_Rect gameboySection = {0, static_cast<int>(menuSize.y), static_cast<int>(gameboyWidth), static_cast<int>(gameboyHeight)};
    SDL_UpdateTexture(gbTexture, NULL, gameboy->ppu.frameBuffer1.data(), gameboy->ppu.GAMEBOY_WIDTH * 3);
    SDL_RenderCopy(renderer, gbTexture, NULL, &gameboySection);

    // audio
    audio.queue(gameboy->apu.takeSamples(), volume);
}


void Emulator::handleInput(SDL_Event &event) {
    if (event.type == SDL_QUIT) running = false;

    if (event.type == SDL_KEYDOWN && event.key.keysym.scancode == SDL_SCANCODE_P) {
        if (gameboy.has_value()) {
            paused = !paused;
        }
    }

    if (gameboy.has_value()) {
        // gameboy->handleInput(event);
            if (event.type == SDL_KEYDOWN) {
            switch (event.key.keysym.scancode) { // reset bit to mark it as active
                case SDL_SCANCODE_UP:
                    gameboy->joyPadProcessor(Gameboy::SELECT_UP, Gameboy::DPAD_SELECT, false); // set bit 2 to 0 for up and bit 4 to 1 for dpad
                    break;
                case SDL_SCANCODE_DOWN:
                    gameboy->joyPadProcessor(Gameboy::START_DOWN, Gameboy::DPAD_SELECT, false); // set bit 3 to 0 for down and bit 4 to 1 for dpad
                    break;
                case SDL_SCANCODE_LEFT:
                    gameboy->joyPadProcessor(Gameboy::B_LEFT, Gameboy::DPAD_SELECT, false); // set bit 1 to 0 for left and bit 4 to 1 for dpad
                    break;
                case SDL_SCANCODE_RIGHT:
                    gameboy->joyPadProcessor(Gameboy::A_RIGHT, Gameboy::DPAD_SELECT, false); // set bit 0 to 0 for right and bit 4 to 1 for dpad
                    break;
                case SDL_SCANCODE_Z: // A
                    gameboy->joyPadProcessor(Gameboy::A_RIGHT, Gameboy::BUTTON_SELECT, false); // set bit 0 to 0 for select and bit 5 to 0 for buttons
                    break;
                case SDL_SCANCODE_X: // B
                    gameboy->joyPadProcessor(Gameboy::B_LEFT, Gameboy::BUTTON_SELECT, false); // set bit 1 to 0 for select and bit 5 to 0 for buttons
                    break;
                case SDL_SCANCODE_RETURN: // Start
                    gameboy->joyPadProcessor(Gameboy::START_DOWN, Gameboy::BUTTON_SELECT, false); // set bit 3 to 0 for select and bit 5 to 0 for buttons
                    break;
                case SDL_SCANCODE_RSHIFT: // Select
                    gameboy->joyPadProcessor(Gameboy::SELECT_UP, Gameboy::BUTTON_SELECT, false); // set bit 2 to 0 for select and bit 5 to 0 for buttons
                    break;
                default:
                    break;
            }
        }
        if (event.type == SDL_KEYUP) { // up means off
            switch (event.key.keysym.scancode) {
                case SDL_SCANCODE_UP:
                    gameboy->joyPadProcessor(Gameboy::SELECT_UP, Gameboy::DPAD_SELECT, true); // set bit 2 to 1 for up and bit 4 to 1 for dpad
                    break;
                case SDL_SCANCODE_DOWN:
                    gameboy->joyPadProcessor(Gameboy::START_DOWN, Gameboy::DPAD_SELECT, true); // set bit 3 to 1 for down and bit 4 to 1 for dpad
                    break;
                case SDL_SCANCODE_LEFT:
                    gameboy->joyPadProcessor(Gameboy::B_LEFT, Gameboy::DPAD_SELECT, true); // set bit 1 to 1 for left and bit 4 to 1 for dpad
                    break;
                case SDL_SCANCODE_RIGHT:
                    gameboy->joyPadProcessor(Gameboy::A_RIGHT, Gameboy::DPAD_SELECT, true); // set bit 0 to 1 for right and bit 4 to 1 for dpad
                    break;
                case SDL_SCANCODE_Z: // A
                    gameboy->joyPadProcessor(Gameboy::A_RIGHT, Gameboy::BUTTON_SELECT, true); // set bit 0 to 1 for A and bit 5 to 1 for buttons
                    break;
                case SDL_SCANCODE_X: // B
                    gameboy->joyPadProcessor(Gameboy::B_LEFT, Gameboy::BUTTON_SELECT, true); // set bit 1 to 1 for B and bit 5 to 1 for buttons
                    break;
                case SDL_SCANCODE_RETURN: // Start
                    gameboy->joyPadProcessor(Gameboy::START_DOWN, Gameboy::BUTTON_SELECT, true); // set bit 3 to 1 for start and bit 5 to 1 for buttons
                    break;
                case SDL_SCANCODE_RSHIFT: // Select
                    gameboy->joyPadProcessor(Gameboy::SELECT_UP, Gameboy::BUTTON_SELECT, true); // set bit 2 to 1 for select and bit 5 to 1 for buttons
                    break;
                default:
                    break;
            }
        }
    }
}


void Emulator::renderMenuBar() {
    static int test = 50;
    ImGui::SetNextWindowSize(ImVec2(100, 200), ImGuiCond_FirstUseEver);
    if (ImGui::BeginMainMenuBar()){
        if (ImGui::BeginMenu("File")){
            if (ImGui::Button("Open File")) {
                fileHandler = getFileFromUser();
                if (fileHandler.isDmg) {
                    gameboy.emplace(fileHandler.readFile());
                    loadSave(); // load game when user boots up game
                    createGameboyTextures();
                } else {
                    printf("no file selected, please select a file to run the emulator\n");
                }
            }
            // TODO implement, need to find a way to move the rom around
            // if (gameboy.has_value()) {
            //     if (ImGui::Button("Reset")) {
            //         gameboy->reset();
            //         createGameboyTextures();
            //     }
            // }
            ImGui::EndMenu();
        }
        if (ImGui::BeginMenu("Settings")) {
            // if(ImGui::SliderInt("Volume", &test, 0, 100)) {
            //     volume = test;
            // }
            ImGui::SliderInt("Volume", &volume, 0, 100);
            ImGui::EndMenu();
        }
        if (gameboy.has_value()) {
            static int winScale = gameboy->ppu.winScale;

            if (winScale > 4) {
                winScale = 4;
            } else if (winScale < 1) {
                winScale = 1;
            }

            if (ImGui::BeginMenu("Window")) {
                ImGui::SetNextItemWidth(40);
               if (ImGui::InputInt("Gameboy Scale (1-4)", &winScale, 1)) {
                gameboy->ppu.winScale = std::clamp(winScale, 1, 4); // set limit to 1-4
               }

            ImGui::SetNextItemWidth(150.0f);
            const char* palOptions[2] = {"Black/White", "Gameboy Green"};
            static int selectedPalIdx = 0;
            const char* selectedPal = palOptions[selectedPalIdx];

            if (ImGui::BeginCombo("Choose Palette", selectedPal)) {
                for (int i = 0; i < IM_COUNTOF(palOptions); i++) {

                    const bool isSelected = (selectedPalIdx == i);
                    if (ImGui::Selectable(palOptions[i], isSelected)) {
                        selectedPalIdx = i;
                    }

                    // focus on the selected one first
                    if (isSelected) {
                        ImGui::SetItemDefaultFocus();
                    }
                }
                ImGui::EndCombo();
            }
            gameboy->ppu.palette.selectedPalette = static_cast<PaletteOptions>(selectedPalIdx);
            ImGui::EndMenu();
            }
            if (ImGui::BeginMenu("Debug")) {
                if (ImGui::Button("Open Gameboy Stats")) {
                    showDebugMenu = true;
                }
                if (ImGui::Button("Show Tile Data")) {
                    showTileData = !showTileData;
                }
                // if (ImGui::Button("Show RAM Contents")) {
                //     doShowRamContents = true;
                // } // this needs lots of work, super laggy
                ImGui::EndMenu();
            }
            if (ImGui::BeginMenu("Save States")) {
                ImGui::Text("come back later");
                ImGui::EndMenu();
            }
        }
        ImGui::EndMainMenuBar();
    }

    if (showDebugMenu) {
        ImGui::SetNextWindowSize(ImVec2(100, 200), ImGuiCond_FirstUseEver);
        // ImGui::SetNextWindowPos(ImVec2(10, 10)); // todo find a way to make this allow for movement

        if (ImGui::Begin("Debug", &showDebugMenu)) {
            Byte lcdcBin = gameboy->mmu.readByte(Mmu::LCDC);
            Byte statBin = gameboy->mmu.readByte(Mmu::STAT);
            Byte bgPal = gameboy->mmu.readByte(Mmu::BGP);
            Byte ly = gameboy->mmu.readByte(Mmu::LY);
            Byte joyp = gameboy->mmu.readByte(Mmu::P1);
            Byte _if = gameboy->mmu.readByte(Mmu::IF);
            Byte _ie = gameboy->mmu.interruptEnableRegister;
            Byte _ime = gameboy->cpu.IME;
            int ch1amp = gameboy->apu.channel1.amplitude;
            int ch2amp = gameboy->apu.channel2.amplitude;
            int ch3amp = gameboy->apu.channel3.amplitude;
            int ch4amp = gameboy->apu.channel4.amplitude;
            ImGui::Text("A: 0x%02x\tF: 0x%02x", gameboy->cpu.A, gameboy->cpu.F);
            ImGui::Text("B: 0x%02x\tC: 0x%02x", gameboy->cpu.B, gameboy->cpu.C);
            ImGui::Text("D: 0x%02x\tE: 0x%02x", gameboy->cpu.D, gameboy->cpu.E);
            ImGui::Text("H: 0x%02x\tL: 0x%02x", gameboy->cpu.H, gameboy->cpu.L);
            ImGui::Text("PC: 0x%04x\tSP: 0x%02x", gameboy->cpu.PC, gameboy->cpu.SP);
            ImGui::Text("LCDC: 0b%s", std::bitset<8>(lcdcBin).to_string().c_str());
            ImGui::Text("STAT: 0b%s", std::bitset<8>(statBin).to_string().c_str());
            ImGui::Text("Palette: 0b%s", std::bitset<8>(bgPal).to_string().c_str());
            ImGui::Text("LY: 0x%02x", ly);
            ImGui::Text("JOYP: 0x%02x", joyp);
            ImGui::Text("Ch 1: %i\t2: %i\t3 %i\t4: %i",ch1amp, ch2amp, ch3amp, ch4amp);
            ImGui::Text("IF: 0x%02x, IE: %02x, IME: %d", _if, _ie, _ime);
        }
        ImGui::End();
    }

    if (doShowRamContents) {
        showRamContents();
    }
}


void Emulator::saveGame() {
    if (gameboy.has_value()) {
        fileHandler.createSaveFile(*gameboy);
    }
}


void Emulator::loadSave() {
    if (gameboy.has_value()) {
        fileHandler.loadSaveFile(*gameboy);
    }
}


FileHandler Emulator::getFileFromUser() {
    nfdchar_t* outPath = nullptr;
    nfdresult_t result = NFD_OpenDialog(&outPath, NULL, NULL, NULL);

    if (result == NFD_OKAY) {
        // std::string filePath(outPath);
        // std::cout << "successfully got file path: " << outPath << std::endl;
        printf("successfully got file path: %s\n", outPath);
        puts(outPath);
        std::string str_filePath(outPath);
        free(outPath);
        return FileHandler(str_filePath);

    } else if (result == NFD_CANCEL) {
        printf("User canceled the dialog.");
    } else {
        // std::cerr << "Error: " << NFD_GetError() << std::endl;
        printf("Error: %s\n", NFD_GetError());
    }
    return FileHandler("");
}