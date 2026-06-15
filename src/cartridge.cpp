#include "cartridge.hpp"

#include <fstream>
#include <iterator>
#include <stdexcept>

namespace {
std::vector<u8> readFile(const std::string& path) {
  std::ifstream file(path, std::ios::binary);
  if (!file) {
    throw std::runtime_error("Unable to open ROM: " + path);
  }
  return {std::istreambuf_iterator<char>(file), std::istreambuf_iterator<char>()};
}
}

Cartridge Cartridge::load(const std::string& path) {
  const auto bytes = readFile(path);
  if (bytes.size() < 16) {
    throw std::runtime_error("ROM is too small for an iNES header.");
  }
  if (bytes[0] != 'N' || bytes[1] != 'E' || bytes[2] != 'S' || bytes[3] != 0x1a) {
    throw std::runtime_error("ROM does not have a valid iNES header.");
  }

  Cartridge cart;
  cart.prgBanks_ = bytes[4];
  cart.chrBanks_ = bytes[5];
  const u8 flags6 = bytes[6];
  const u8 flags7 = bytes[7];
  cart.mapper_ = (flags6 >> 4) | (flags7 & 0xf0);
  if (cart.mapper_ != 0 && cart.mapper_ != 4) {
    throw std::runtime_error("Only Mapper 0 / NROM and Mapper 4 / MMC3 are supported right now.");
  }

  if ((flags6 & 0x08) != 0) {
    cart.mirroring_ = Mirroring::FourScreen;
    cart.fourScreen_ = true;
  } else {
    cart.mirroring_ = (flags6 & 0x01) != 0 ? Mirroring::Vertical : Mirroring::Horizontal;
  }

  const bool hasTrainer = (flags6 & 0x04) != 0;
  std::size_t offset = 16 + (hasTrainer ? 512 : 0);
  const std::size_t prgSize = static_cast<std::size_t>(cart.prgBanks_) * 0x4000;
  const std::size_t chrSize = static_cast<std::size_t>(cart.chrBanks_) * 0x2000;

  if (bytes.size() < offset + prgSize + chrSize) {
    throw std::runtime_error("ROM ended before PRG/CHR data was complete.");
  }

  cart.prgRom_.assign(bytes.begin() + static_cast<long>(offset),
                      bytes.begin() + static_cast<long>(offset + prgSize));
  offset += prgSize;

  cart.usesChrRam_ = cart.chrBanks_ == 0;
  if (cart.usesChrRam_) {
    cart.chr_.assign(0x2000, 0);
  } else {
    cart.chr_.assign(bytes.begin() + static_cast<long>(offset),
                     bytes.begin() + static_cast<long>(offset + chrSize));
  }

  return cart;
}

u8 Cartridge::cpuRead(u16 address) const {
  if (address >= 0x6000 && address <= 0x7fff) {
    return prgRam_[address - 0x6000];
  }
  if (address >= 0x8000) {
    if (mapper_ == 4) {
      return prgRom_[mapper4PrgAddress(address)];
    }
    const u32 mapped = prgBanks_ == 1 ? (address - 0x8000) % 0x4000 : (address - 0x8000);
    return prgRom_[mapped % prgRom_.size()];
  }
  return 0;
}

void Cartridge::cpuWrite(u16 address, u8 value) {
  if (address >= 0x6000 && address <= 0x7fff) {
    prgRam_[address - 0x6000] = value;
    return;
  }

  if (mapper_ == 4 && address >= 0x8000) {
    const bool odd = (address & 1) != 0;
    if (address <= 0x9fff) {
      if (!odd) {
        bankSelect_ = value;
      } else {
        bankRegisters_[bankSelect_ & 0x07] = value;
      }
    } else if (address <= 0xbfff) {
      if (!odd && !fourScreen_) {
        mirroring_ = (value & 1) != 0 ? Mirroring::Horizontal : Mirroring::Vertical;
      }
    } else if (address <= 0xdfff) {
      if (!odd) {
        irqLatch_ = value;
      } else {
        irqCounter_ = 0;
      }
    } else {
      if (!odd) {
        irqEnabled_ = false;
        irqPending_ = false;
      } else {
        irqEnabled_ = true;
      }
    }
  }
}

u8 Cartridge::ppuRead(u16 address) const {
  if (mapper_ == 4) {
    return chr_[mapper4ChrAddress(address)];
  }
  return chr_[address % chr_.size()];
}

void Cartridge::ppuWrite(u16 address, u8 value) {
  if (usesChrRam_) {
    const u32 mapped = mapper_ == 4 ? mapper4ChrAddress(address) : address % chr_.size();
    chr_[mapped] = value;
  }
}

void Cartridge::notifyScanline() {
  if (mapper_ != 4) {
    return;
  }

  if (irqCounter_ == 0) {
    irqCounter_ = irqLatch_;
  } else {
    --irqCounter_;
    if (irqCounter_ == 0 && irqEnabled_) {
      irqPending_ = true;
    }
  }
}

std::string Cartridge::mirroringName() const {
  switch (mirroring_) {
    case Mirroring::Horizontal:
      return "horizontal";
    case Mirroring::Vertical:
      return "vertical";
    case Mirroring::FourScreen:
      return "four-screen";
  }
  return "unknown";
}

u32 Cartridge::mapper4PrgAddress(u16 address) const {
  const u32 bankCount = static_cast<u32>(prgRom_.size() / 0x2000);
  const u32 lastBank = bankCount - 1;
  const u32 secondLastBank = bankCount - 2;
  const u32 selectedBank6 = bankRegisters_[6] % bankCount;
  const u32 selectedBank7 = bankRegisters_[7] % bankCount;
  const bool prgMode = (bankSelect_ & 0x40) != 0;

  u32 bank = 0;
  if (address <= 0x9fff) {
    bank = prgMode ? secondLastBank : selectedBank6;
  } else if (address <= 0xbfff) {
    bank = selectedBank7;
  } else if (address <= 0xdfff) {
    bank = prgMode ? selectedBank6 : secondLastBank;
  } else {
    bank = lastBank;
  }

  return (bank * 0x2000 + (address & 0x1fff)) % prgRom_.size();
}

u32 Cartridge::mapper4ChrAddress(u16 address) const {
  const u32 bankCount = static_cast<u32>(chr_.size() / 0x0400);
  const bool chrMode = (bankSelect_ & 0x80) != 0;
  const u16 slot = address / 0x0400;
  const u16 offset = address & 0x03ff;
  u32 bank = 0;

  if (!chrMode) {
    switch (slot) {
      case 0: bank = bankRegisters_[0] & 0xfe; break;
      case 1: bank = (bankRegisters_[0] & 0xfe) + 1; break;
      case 2: bank = bankRegisters_[1] & 0xfe; break;
      case 3: bank = (bankRegisters_[1] & 0xfe) + 1; break;
      case 4: bank = bankRegisters_[2]; break;
      case 5: bank = bankRegisters_[3]; break;
      case 6: bank = bankRegisters_[4]; break;
      default: bank = bankRegisters_[5]; break;
    }
  } else {
    switch (slot) {
      case 0: bank = bankRegisters_[2]; break;
      case 1: bank = bankRegisters_[3]; break;
      case 2: bank = bankRegisters_[4]; break;
      case 3: bank = bankRegisters_[5]; break;
      case 4: bank = bankRegisters_[0] & 0xfe; break;
      case 5: bank = (bankRegisters_[0] & 0xfe) + 1; break;
      case 6: bank = bankRegisters_[1] & 0xfe; break;
      default: bank = (bankRegisters_[1] & 0xfe) + 1; break;
    }
  }

  return ((bank % bankCount) * 0x0400 + offset) % chr_.size();
}
