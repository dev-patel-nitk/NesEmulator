#pragma once

#include "types.hpp"

#include <array>
#include <string>
#include <vector>

enum class Mirroring {
  Horizontal,
  Vertical,
  FourScreen,
};

class Cartridge {
public:
  static Cartridge load(const std::string& path);

  u8 cpuRead(u16 address) const;
  void cpuWrite(u16 address, u8 value);
  u8 ppuRead(u16 address) const;
  void ppuWrite(u16 address, u8 value);
  void notifyScanline();
  bool irqPending() const { return irqPending_; }
  void clearIrq() { irqPending_ = false; }

  int mapper() const { return mapper_; }
  int prgBanks() const { return prgBanks_; }
  int chrBanks() const { return chrBanks_; }
  bool usesChrRam() const { return usesChrRam_; }
  Mirroring mirroring() const { return mirroring_; }
  std::string mirroringName() const;

private:
  std::vector<u8> prgRom_;
  std::vector<u8> chr_;
  std::array<u8, 0x2000> prgRam_{};
  std::array<u8, 8> bankRegisters_{};
  int mapper_ = 0;
  int prgBanks_ = 0;
  int chrBanks_ = 0;
  bool usesChrRam_ = false;
  Mirroring mirroring_ = Mirroring::Horizontal;
  bool fourScreen_ = false;
  u8 bankSelect_ = 0;
  u8 irqLatch_ = 0;
  u8 irqCounter_ = 0;
  bool irqEnabled_ = false;
  bool irqPending_ = false;

  u32 mapper4ChrAddress(u16 address) const;
  u32 mapper4PrgAddress(u16 address) const;
};
