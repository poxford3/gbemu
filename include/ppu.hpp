#include <SDL2/SDL.h>
#include <iostream>
#include <stdint.h>
#include <cstdint>
#include "cpu/cpu.hpp"
#include "utils/palette.hpp"
#include "utils/types.hpp"

#ifndef PPU_HPP
#define PPU_HPP

class Ppu {
    public:
        Palette palette;

        // bool running;
        bool paused = false; // used to pause the emulator when debugging
        int scanlineCounter;

        Ppu();
        ~Ppu();
        void reset();

        int winScale = 2; // used to change the size of the gameboy screen
        uint EMULATOR_SCREEN_WIDTH() const { return GAMEBOY_WIDTH * winScale; };
        uint EMULATOR_SCREEN_HEIGHT() const { return GAMEBOY_HEIGHT * winScale; };
        uint EMULATOR_TILEDATA_WIDTH() const { return TILEDATA_WIDTH * winScale; };
        uint EMULATOR_TILEDATA_HEIGHT() const { return TILEDATA_HEIGHT * winScale; };
        static const uint GAMEBOY_HEIGHT = 144;
        static const uint GAMEBOY_WIDTH = 160;
        static const uint MEMORY_SECTION_WIDTH = 400;
        static const uint TILEDATA_HEIGHT = 192;
        static const uint TILEDATA_WIDTH = 128;


        // 3 bytes per pixel for background
        static const uint frameBufferSize = GAMEBOY_HEIGHT * GAMEBOY_WIDTH * 3;
        // 2 swapable frame buffers to always show what's ready
        std::array<Byte, frameBufferSize> frameBuffer1;
        std::array<Byte, frameBufferSize> frameBuffer2;
        std::array<Byte, TILEDATA_HEIGHT * TILEDATA_WIDTH * 3> tileData;
        void updateGraphics(Mmu &memory, uint cycles);
        void loadTileData(Mmu &memory);
    private:
        static const Word oamStart = 0xFE00;
        static const Byte oamSize = 0x9F;

        // PPU mode lengths
        static const Word MODE3LEN = 172;
        static const Word MODE2LEN = 80;
        static const Word MODE1LEN = 4560;
        static const Word MODE0LEN = 456 - (MODE2LEN + MODE3LEN);

        bool oldIntCheck; // this checks whether the conditions have been met for an LCD int

        enum PpuMode {
            HBLANK = 0,
            VBLANK = 1,
            OAM = 2,
            DRAWING = 3
        };

        enum LCDStatus { // bits 3-6 used for interrupts
            LYC_INT = 6,
            MODE2_INT = 5,
            MODE1_INT = 4,
            MODE0_INT = 3,
            LYC_FLAG = 2, // LY == LYC
            PPU_MODE_H = 1, // high bit of ppu mode
            PPU_MODE_L = 0  // low bit of ppu mode
        };

        enum LCDControl {
            LCD_PPU_ENABLE = 7,         // 0 = Off; 1 = On
            WIN_TILE_MAP_SELECT = 6,    // 0 = 9800–9BFF; 1 = 9C00–9FFF
            WIN_ENABLE = 5,             // 0 = Off; 1 = On
            BG_WIN_TILE_DATA_SELECT = 4,// 0 = 8800–97FF; 1 = 8000–8FFF
            BG_TILE_MAP_SELECT = 3,     // 0 = 9800–9BFF; 1 = 9C00–9FFF
            OBJ_SIZE = 2,               // 0 = 8x8; 1 = 8x16
            OBJ_ENABLE = 1,             // 0 = Off; 1 = On
            BG_WIN_ENABLE = 0           // 0 = Off; 1 = On (different for CGB)
        };

        bool winYcondition; // used to check if window can be rendered
        int windowLineCounter; // tracks how many lines of the window have been rendered
        void loadOamToFrameBuffer(Mmu &memory, Byte &currentLine, Byte &lcdc); // load sprites in, can potentially rename
        void loadWinToFrameBuffer(Mmu &memory, Byte &currentLine, Byte &lcdc);
        void loadBgToFrameBuffer(Mmu &memory, Byte &currentLine, Byte &lcdc);
        void renderScanline(Mmu &memory, Byte &currentLine, Byte &lcdc);
        void LCDStatus(Mmu &memory, Byte &lcdc);
};

#endif