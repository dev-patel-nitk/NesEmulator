#include "ppu.hpp"

#include <algorithm>

namespace {
constexpr std::array<std::array<u8, 3>, 64> kNesPalette = {{
  {{84, 84, 84}}, {{0, 30, 116}}, {{8, 16, 144}}, {{48, 0, 136}},
  {{68, 0, 100}}, {{92, 0, 48}}, {{84, 4, 0}}, {{60, 24, 0}},
  {{32, 42, 0}}, {{8, 58, 0}}, {{0, 64, 0}}, {{0, 60, 0}},
  {{0, 50, 60}}, {{0, 0, 0}}, {{0, 0, 0}}, {{0, 0, 0}},
  {{152, 150, 152}}, {{8, 76, 196}}, {{48, 50, 236}}, {{92, 30, 228}},
  {{136, 20, 176}}, {{160, 20, 100}}, {{152, 34, 32}}, {{120, 60, 0}},
  {{84, 90, 0}}, {{40, 114, 0}}, {{8, 124, 0}}, {{0, 118, 40}},
  {{0, 102, 120}}, {{0, 0, 0}}, {{0, 0, 0}}, {{0, 0, 0}},
  {{236, 238, 236}}, {{76, 154, 236}}, {{120, 124, 236}}, {{176, 98, 236}},
  {{228, 84, 236}}, {{236, 88, 180}}, {{236, 106, 100}}, {{212, 136, 32}},
  {{160, 170, 0}}, {{116, 196, 0}}, {{76, 208, 32}}, {{56, 204, 108}},
  {{56, 180, 204}}, {{60, 60, 60}}, {{0, 0, 0}}, {{0, 0, 0}},
  {{236, 238, 236}}, {{168, 204, 236}}, {{188, 188, 236}}, {{212, 178, 236}},
  {{236, 174, 236}}, {{236, 174, 212}}, {{236, 180, 176}}, {{228, 196, 144}},
  {{204, 210, 120}}, {{180, 222, 120}}, {{168, 226, 144}}, {{152, 226, 180}},
  {{160, 214, 228}}, {{160, 162, 160}}, {{0, 0, 0}}, {{0, 0, 0}},
}};

u16 normalizePaletteAddress(u16 address) {
  address &= 0x001f;
  if (address == 0x10) return 0x00;
  if (address == 0x14) return 0x04;
  if (address == 0x18) return 0x08;
  if (address == 0x1c) return 0x0c;
  return address;
}
}

PPU::PPU(Cartridge& cartridge) : cartridge_(cartridge) {
  reset();
}

void PPU::reset() {
  nametable_.fill(0);
  palette_.fill(0);
  frame_.fill(0);
  oam.fill(0xff);
  ctrl_ = 0;
  mask_ = 0;
  status_ = 0;
  oamAddress_ = 0;
  vramAddress_ = 0;
  tempAddress_ = 0;
  fineX_ = 0;
  scrollX_ = 0;
  scrollY_ = 0;
  writeToggle_ = false;
  readBuffer_ = 0;
  scanline_ = 0;
  dot_ = 0;
  frameComplete = false;
  nmiRequested = false;
}

void PPU::step() {
  if (scanline_ >= 0 && scanline_ < 240 && dot_ >= 1 && dot_ <= 256) {
    renderPixel();
  }

  if (scanline_ == 241 && dot_ == 1) {
    status_ |= 0x80;
    if ((ctrl_ & 0x80) != 0) {
      nmiRequested = true;
    }
  }

  if (scanline_ >= 0 && scanline_ < 240 && dot_ == 260 && (mask_ & 0x18) != 0) {
    cartridge_.notifyScanline();
  }

  if (scanline_ == 261 && dot_ == 1) {
    status_ &= static_cast<u8>(~0xe0);
  }

  ++dot_;
  if (dot_ > 340) {
    dot_ = 0;
    ++scanline_;
    if (scanline_ > 261) {
      scanline_ = 0;
      frameComplete = true;
    }
  }
}

u8 PPU::cpuRead(u16 registerAddress) {
  switch (registerAddress & 7) {
    case 2: {
      const u8 value = static_cast<u8>((status_ & 0xe0) | (readBuffer_ & 0x1f));
      status_ &= static_cast<u8>(~0x80);
      writeToggle_ = false;
      return value;
    }
    case 4:
      return oam[oamAddress_];
    case 7: {
      const u16 address = vramAddress_ & 0x3fff;
      u8 value = ppuRead(address);
      if (address < 0x3f00) {
        std::swap(value, readBuffer_);
      } else {
        readBuffer_ = ppuRead(address - 0x1000);
      }
      vramAddress_ = static_cast<u16>(vramAddress_ + ((ctrl_ & 0x04) != 0 ? 32 : 1));
      return value;
    }
    default:
      return readBuffer_;
  }
}

void PPU::cpuWrite(u16 registerAddress, u8 value) {
  switch (registerAddress & 7) {
    case 0:
      ctrl_ = value;
      tempAddress_ = static_cast<u16>((tempAddress_ & 0xf3ff) | ((value & 0x03) << 10));
      break;
    case 1:
      mask_ = value;
      break;
    case 3:
      oamAddress_ = value;
      break;
    case 4:
      oam[oamAddress_++] = value;
      break;
    case 5:
      if (!writeToggle_) {
        scrollX_ = value;
        fineX_ = value & 0x07;
        tempAddress_ = static_cast<u16>((tempAddress_ & 0xffe0) | (value >> 3));
      } else {
        scrollY_ = value;
        tempAddress_ = static_cast<u16>((tempAddress_ & 0x8fff) | ((value & 0x07) << 12));
        tempAddress_ = static_cast<u16>((tempAddress_ & 0xfc1f) | ((value & 0xf8) << 2));
      }
      writeToggle_ = !writeToggle_;
      break;
    case 6:
      if (!writeToggle_) {
        tempAddress_ = static_cast<u16>((tempAddress_ & 0x00ff) | ((value & 0x3f) << 8));
      } else {
        tempAddress_ = static_cast<u16>((tempAddress_ & 0xff00) | value);
        vramAddress_ = tempAddress_;
      }
      writeToggle_ = !writeToggle_;
      break;
    case 7:
      ppuWrite(vramAddress_ & 0x3fff, value);
      vramAddress_ = static_cast<u16>(vramAddress_ + ((ctrl_ & 0x04) != 0 ? 32 : 1));
      break;
    default:
      break;
  }
}

u8 PPU::ppuRead(u16 address) const {
  address &= 0x3fff;
  if (address < 0x2000) {
    return cartridge_.ppuRead(address);
  }
  if (address < 0x3f00) {
    return nametable_[mirrorNametableAddress(address)];
  }
  return paletteRead(address);
}

void PPU::ppuWrite(u16 address, u8 value) {
  address &= 0x3fff;
  if (address < 0x2000) {
    cartridge_.ppuWrite(address, value);
  } else if (address < 0x3f00) {
    nametable_[mirrorNametableAddress(address)] = value;
  } else {
    paletteWrite(address, value);
  }
}

u16 PPU::mirrorNametableAddress(u16 address) const {
  const u16 offset = static_cast<u16>((address - 0x2000) & 0x0fff);
  const u16 table = offset / 0x0400;
  const u16 inner = offset % 0x0400;

  if (cartridge_.mirroring() == Mirroring::Vertical) {
    return static_cast<u16>((table % 2) * 0x0400 + inner);
  }
  if (cartridge_.mirroring() == Mirroring::Horizontal) {
    return static_cast<u16>((table / 2) * 0x0400 + inner);
  }
  return offset % 0x0800;
}

u8 PPU::paletteRead(u16 address) const {
  return palette_[normalizePaletteAddress(address)] & 0x3f;
}

void PPU::paletteWrite(u16 address, u8 value) {
  palette_[normalizePaletteAddress(address)] = value & 0x3f;
}

void PPU::renderPixel() {
  const int x = dot_ - 1;
  const int y = scanline_;
  bool bgOpaque = false;
  bool spriteOpaque = false;
  u8 color = backgroundPixel(x, y, bgOpaque);
  const u8 spriteColor = spritePixel(x, y, bgOpaque, spriteOpaque);
  if (spriteOpaque) {
    color = spriteColor;
  }

  const auto rgb = paletteColor(color);
  const std::size_t index = static_cast<std::size_t>((y * 256 + x) * 3);
  frame_[index] = rgb[0];
  frame_[index + 1] = rgb[1];
  frame_[index + 2] = rgb[2];
}

std::array<u8, 3> PPU::paletteColor(u8 index) const {
  return kNesPalette[index & 0x3f];
}

u8 PPU::backgroundPixel(int x, int y, bool& opaque) {
  opaque = false;
  if ((mask_ & 0x08) == 0) {
    return paletteRead(0x3f00);
  }

  const int scrolledX = x + scrollX_;
  const int scrolledY = y + scrollY_;
  const int baseX = ctrl_ & 1;
  const int baseY = (ctrl_ >> 1) & 1;
  const int nameX = (baseX + scrolledX / 256) & 1;
  const int nameY = (baseY + scrolledY / 240) & 1;
  const int nt = nameY * 2 + nameX;
  const int tileX = (scrolledX % 256) / 8;
  const int tileY = (scrolledY % 240) / 8;
  const int fineY = scrolledY & 7;
  const int fineBit = 7 - (scrolledX & 7);

  const u16 nametableBase = static_cast<u16>(0x2000 + nt * 0x400);
  const u8 tile = ppuRead(static_cast<u16>(nametableBase + tileY * 32 + tileX));
  const u16 patternBase = (ctrl_ & 0x10) != 0 ? 0x1000 : 0x0000;
  const u16 patternAddress = static_cast<u16>(patternBase + tile * 16 + fineY);
  const u8 lo = ppuRead(patternAddress);
  const u8 hi = ppuRead(static_cast<u16>(patternAddress + 8));
  const u8 pixel = static_cast<u8>(((hi >> fineBit) & 1) << 1 | ((lo >> fineBit) & 1));
  if (pixel == 0) {
    return paletteRead(0x3f00);
  }

  const u16 attrAddress = static_cast<u16>(nametableBase + 0x03c0 + (tileY / 4) * 8 + (tileX / 4));
  const u8 attr = ppuRead(attrAddress);
  const int quadrant = ((tileY % 4) / 2) * 2 + ((tileX % 4) / 2);
  const u8 palette = static_cast<u8>((attr >> (quadrant * 2)) & 0x03);
  opaque = true;
  return paletteRead(static_cast<u16>(0x3f00 + palette * 4 + pixel));
}

u8 PPU::spritePixel(int x, int y, bool bgOpaque, bool& opaque) {
  opaque = false;
  if ((mask_ & 0x10) == 0) {
    return 0;
  }

  const bool tallSprites = (ctrl_ & 0x20) != 0;
  const int spriteHeight = tallSprites ? 16 : 8;

  for (int i = 63; i >= 0; --i) {
    const int offset = i * 4;
    const int spriteY = static_cast<int>(oam[offset]) + 1;
    const int spriteX = oam[offset + 3];
    if (x < spriteX || x >= spriteX + 8 || y < spriteY || y >= spriteY + spriteHeight) {
      continue;
    }

    u8 tile = oam[offset + 1];
    const u8 attr = oam[offset + 2];
    int localX = x - spriteX;
    int localY = y - spriteY;
    if ((attr & 0x40) != 0) localX = 7 - localX;
    if ((attr & 0x80) != 0) localY = spriteHeight - 1 - localY;

    u16 patternBase = (ctrl_ & 0x08) != 0 ? 0x1000 : 0x0000;
    if (tallSprites) {
      patternBase = static_cast<u16>((tile & 1) * 0x1000);
      tile &= 0xfe;
      if (localY >= 8) {
        tile++;
        localY -= 8;
      }
    }

    const u16 patternAddress = static_cast<u16>(patternBase + tile * 16 + localY);
    const int bit = 7 - localX;
    const u8 lo = ppuRead(patternAddress);
    const u8 hi = ppuRead(static_cast<u16>(patternAddress + 8));
    const u8 pixel = static_cast<u8>(((hi >> bit) & 1) << 1 | ((lo >> bit) & 1));
    if (pixel == 0) {
      continue;
    }

    if (i == 0 && bgOpaque) {
      status_ |= 0x40;
    }
    const bool behindBackground = (attr & 0x20) != 0;
    if (behindBackground && bgOpaque) {
      continue;
    }

    opaque = true;
    const u8 palette = static_cast<u8>(attr & 0x03);
    return paletteRead(static_cast<u16>(0x3f10 + palette * 4 + pixel));
  }
  return 0;
}
