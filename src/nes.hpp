#pragma once

#include "bus.hpp"
#include "cartridge.hpp"
#include "controller.hpp"
#include "cpu.hpp"

#include <array>
#include <string>

class NES {
public:
  explicit NES(Cartridge cartridge);

  void reset();
  void runFrame();
  void saveFramePPM(const std::string& path) const;
  void setButton(Controller::Button button, bool pressed);
  const std::array<u8, 256 * 240 * 3>& frame() const;

  const Cartridge& cartridge() const { return cartridge_; }

private:
  Cartridge cartridge_;
  Bus bus_;
  CPU cpu_;
};
