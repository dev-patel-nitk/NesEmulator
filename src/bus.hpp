#pragma once

#include "cartridge.hpp"
#include "controller.hpp"
#include "ppu.hpp"
#include "types.hpp"

#include <array>

class Bus {
public:
  explicit Bus(Cartridge& cartridge);

  u8 cpuRead(u16 address);
  void cpuWrite(u16 address, u8 value);

  Cartridge& cartridge;
  PPU ppu;
  Controller controller1;
  Controller controller2;

private:
  std::array<u8, 0x0800> ram_{};
};
