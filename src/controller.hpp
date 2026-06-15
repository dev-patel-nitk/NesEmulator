#pragma once

#include "types.hpp"

class Controller {
public:
  enum Button : u8 {
    A = 0,
    B = 1,
    Select = 2,
    Start = 3,
    Up = 4,
    Down = 5,
    Left = 6,
    Right = 7,
  };

  void setButton(Button button, bool pressed) {
    if (pressed) {
      state_ |= static_cast<u8>(1u << button);
    } else {
      state_ &= static_cast<u8>(~(1u << button));
    }
  }

  void write(u8 value) {
    strobe_ = (value & 1) != 0;
    if (strobe_) {
      shift_ = state_;
    }
  }

  u8 read() {
    const u8 value = (shift_ & 1) | 0x40;
    if (!strobe_) {
      shift_ = static_cast<u8>((shift_ >> 1) | 0x80);
    } else {
      shift_ = state_;
    }
    return value;
  }

private:
  u8 state_ = 0;
  u8 shift_ = 0;
  bool strobe_ = false;
};
