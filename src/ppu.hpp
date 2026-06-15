#pragma once

#include "cartridge.hpp"
#include "types.hpp"

#include <array>

class PPU {
public:
  explicit PPU(Cartridge& cartridge);

  void reset();
  void step();

  u8 cpuRead(u16 registerAddress);
  void cpuWrite(u16 registerAddress, u8 value);

  u8 ppuRead(u16 address) const;
  void ppuWrite(u16 address, u8 value);

  const std::array<u8, 256 * 240 * 3>& frame() const { return frame_; }

  bool frameComplete = false;
  bool nmiRequested = false;
  std::array<u8, 256> oam{};

private:
  u16 mirrorNametableAddress(u16 address) const;
  u8 paletteRead(u16 address) const;
  void paletteWrite(u16 address, u8 value);
  void renderPixel();
  std::array<u8, 3> paletteColor(u8 index) const;
  u8 backgroundPixel(int x, int y, bool& opaque);
  u8 spritePixel(int x, int y, bool bgOpaque, bool& opaque);

  Cartridge& cartridge_;
  std::array<u8, 0x800> nametable_{};
  std::array<u8, 32> palette_{};
  std::array<u8, 256 * 240 * 3> frame_{};

  u8 ctrl_ = 0;
  u8 mask_ = 0;
  u8 status_ = 0;
  u8 oamAddress_ = 0;
  u16 vramAddress_ = 0;
  u16 tempAddress_ = 0;
  u8 fineX_ = 0;
  u8 scrollX_ = 0;
  u8 scrollY_ = 0;
  bool writeToggle_ = false;
  u8 readBuffer_ = 0;
  int scanline_ = 0;
  int dot_ = 0;
};
