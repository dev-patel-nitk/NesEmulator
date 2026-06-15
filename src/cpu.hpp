#pragma once

#include "types.hpp"

class Bus;

class CPU {
public:
  explicit CPU(Bus& bus);

  void reset();
  void nmi();
  void irq();
  int step();

  u16 pc() const { return pc_; }

private:
  enum Flag : u8 {
    Carry = 1 << 0,
    Zero = 1 << 1,
    InterruptDisable = 1 << 2,
    Decimal = 1 << 3,
    Break = 1 << 4,
    Unused = 1 << 5,
    Overflow = 1 << 6,
    Negative = 1 << 7,
  };

  u8 read(u16 address);
  void write(u16 address, u8 value);
  u8 fetch();
  u16 read16(u16 address);
  u16 read16Bug(u16 address);

  u16 zp();
  u16 zpx();
  u16 zpy();
  u16 abs();
  u16 absx(bool& crossed);
  u16 absy(bool& crossed);
  u16 indx();
  u16 indy(bool& crossed);

  bool get(Flag flag) const;
  void set(Flag flag, bool enabled);
  void setZN(u8 value);
  void push(u8 value);
  u8 pull();
  void push16(u16 value);
  u16 pull16();

  void adc(u8 value);
  void sbc(u8 value);
  void compare(u8 reg, u8 value);
  u8 aslValue(u8 value);
  u8 lsrValue(u8 value);
  u8 rolValue(u8 value);
  u8 rorValue(u8 value);
  int branch(bool condition);
  void interrupt(u16 vector, bool brk);

  Bus& bus_;
  u8 a_ = 0;
  u8 x_ = 0;
  u8 y_ = 0;
  u8 sp_ = 0xfd;
  u8 status_ = Unused | InterruptDisable;
  u16 pc_ = 0;
};
