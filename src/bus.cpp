#include "bus.hpp"

Bus::Bus(Cartridge& cart) : cartridge(cart), ppu(cart) {}

u8 Bus::cpuRead(u16 address) {
  if (address <= 0x1fff) {
    return ram_[address & 0x07ff];
  }
  if (address >= 0x2000 && address <= 0x3fff) {
    return ppu.cpuRead(address & 0x0007);
  }
  if (address == 0x4016) {
    return controller1.read();
  }
  if (address == 0x4017) {
    return controller2.read();
  }
  if (address >= 0x6000) {
    return cartridge.cpuRead(address);
  }
  return 0;
}

void Bus::cpuWrite(u16 address, u8 value) {
  if (address <= 0x1fff) {
    ram_[address & 0x07ff] = value;
    return;
  }
  if (address >= 0x2000 && address <= 0x3fff) {
    ppu.cpuWrite(address & 0x0007, value);
    return;
  }
  if (address == 0x4014) {
    const u16 base = static_cast<u16>(value << 8);
    for (u16 i = 0; i < 256; ++i) {
      ppu.oam[i] = cpuRead(static_cast<u16>(base + i));
    }
    return;
  }
  if (address == 0x4016) {
    controller1.write(value);
    controller2.write(value);
    return;
  }
  if (address >= 0x6000) {
    cartridge.cpuWrite(address, value);
  }
}
