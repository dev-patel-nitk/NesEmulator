#include "nes.hpp"

#include <fstream>
#include <stdexcept>

NES::NES(Cartridge cartridge)
    : cartridge_(std::move(cartridge)), bus_(cartridge_), cpu_(bus_) {
  reset();
}

void NES::reset() {
  bus_.ppu.reset();
  cpu_.reset();
}

void NES::runFrame() {
  bus_.ppu.frameComplete = false;
  while (!bus_.ppu.frameComplete) {
    const int cpuCycles = cpu_.step();
    for (int i = 0; i < cpuCycles * 3; ++i) {
      bus_.ppu.step();
      if (bus_.ppu.nmiRequested) {
        bus_.ppu.nmiRequested = false;
        cpu_.nmi();
      }
      if (cartridge_.irqPending()) {
        cartridge_.clearIrq();
        cpu_.irq();
      }
    }
  }
}

void NES::saveFramePPM(const std::string& path) const {
  std::ofstream file(path, std::ios::binary);
  if (!file) {
    throw std::runtime_error("Unable to write frame: " + path);
  }

  file << "P6\n256 240\n255\n";
  const auto& frame = bus_.ppu.frame();
  file.write(reinterpret_cast<const char*>(frame.data()), static_cast<std::streamsize>(frame.size()));
}

void NES::setButton(Controller::Button button, bool pressed) {
  bus_.controller1.setButton(button, pressed);
}

const std::array<u8, 256 * 240 * 3>& NES::frame() const {
  return bus_.ppu.frame();
}
