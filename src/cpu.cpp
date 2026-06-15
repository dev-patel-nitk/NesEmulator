#include "cpu.hpp"

#include "bus.hpp"

CPU::CPU(Bus& bus) : bus_(bus) {}

void CPU::reset() {
  a_ = 0;
  x_ = 0;
  y_ = 0;
  sp_ = 0xfd;
  status_ = Unused | InterruptDisable;
  pc_ = read16(0xfffc);
}

void CPU::nmi() {
  interrupt(0xfffa, false);
}

void CPU::irq() {
  if (!get(InterruptDisable)) {
    interrupt(0xfffe, false);
  }
}

u8 CPU::read(u16 address) {
  return bus_.cpuRead(address);
}

void CPU::write(u16 address, u8 value) {
  bus_.cpuWrite(address, value);
}

u8 CPU::fetch() {
  return read(pc_++);
}

u16 CPU::read16(u16 address) {
  const u8 lo = read(address);
  const u8 hi = read(static_cast<u16>(address + 1));
  return static_cast<u16>(lo | (hi << 8));
}

u16 CPU::read16Bug(u16 address) {
  const u8 lo = read(address);
  const u16 hiAddress = static_cast<u16>((address & 0xff00) | ((address + 1) & 0x00ff));
  const u8 hi = read(hiAddress);
  return static_cast<u16>(lo | (hi << 8));
}

u16 CPU::zp() { return fetch(); }
u16 CPU::zpx() { return static_cast<u8>(fetch() + x_); }
u16 CPU::zpy() { return static_cast<u8>(fetch() + y_); }

u16 CPU::abs() {
  const u8 lo = fetch();
  const u8 hi = fetch();
  return static_cast<u16>(lo | (hi << 8));
}

u16 CPU::absx(bool& crossed) {
  const u16 base = abs();
  const u16 address = static_cast<u16>(base + x_);
  crossed = (base & 0xff00) != (address & 0xff00);
  return address;
}

u16 CPU::absy(bool& crossed) {
  const u16 base = abs();
  const u16 address = static_cast<u16>(base + y_);
  crossed = (base & 0xff00) != (address & 0xff00);
  return address;
}

u16 CPU::indx() {
  const u8 pointer = static_cast<u8>(fetch() + x_);
  return static_cast<u16>(read(pointer) | (read(static_cast<u8>(pointer + 1)) << 8));
}

u16 CPU::indy(bool& crossed) {
  const u8 pointer = fetch();
  const u16 base = static_cast<u16>(read(pointer) | (read(static_cast<u8>(pointer + 1)) << 8));
  const u16 address = static_cast<u16>(base + y_);
  crossed = (base & 0xff00) != (address & 0xff00);
  return address;
}

bool CPU::get(Flag flag) const {
  return (status_ & flag) != 0;
}

void CPU::set(Flag flag, bool enabled) {
  if (enabled) {
    status_ |= flag;
  } else {
    status_ &= static_cast<u8>(~flag);
  }
}

void CPU::setZN(u8 value) {
  set(Zero, value == 0);
  set(Negative, (value & 0x80) != 0);
}

void CPU::push(u8 value) {
  write(static_cast<u16>(0x0100 | sp_), value);
  --sp_;
}

u8 CPU::pull() {
  ++sp_;
  return read(static_cast<u16>(0x0100 | sp_));
}

void CPU::push16(u16 value) {
  push(static_cast<u8>(value >> 8));
  push(static_cast<u8>(value & 0xff));
}

u16 CPU::pull16() {
  const u8 lo = pull();
  const u8 hi = pull();
  return static_cast<u16>(lo | (hi << 8));
}

void CPU::adc(u8 value) {
  const u16 sum = static_cast<u16>(a_ + value + (get(Carry) ? 1 : 0));
  const u8 result = static_cast<u8>(sum);
  set(Carry, sum > 0xff);
  set(Overflow, ((~(a_ ^ value) & (a_ ^ result)) & 0x80) != 0);
  a_ = result;
  setZN(a_);
}

void CPU::sbc(u8 value) {
  adc(static_cast<u8>(value ^ 0xff));
}

void CPU::compare(u8 reg, u8 value) {
  const u8 result = static_cast<u8>(reg - value);
  set(Carry, reg >= value);
  setZN(result);
}

u8 CPU::aslValue(u8 value) {
  set(Carry, (value & 0x80) != 0);
  value = static_cast<u8>(value << 1);
  setZN(value);
  return value;
}

u8 CPU::lsrValue(u8 value) {
  set(Carry, (value & 0x01) != 0);
  value = static_cast<u8>(value >> 1);
  setZN(value);
  return value;
}

u8 CPU::rolValue(u8 value) {
  const bool carryIn = get(Carry);
  set(Carry, (value & 0x80) != 0);
  value = static_cast<u8>((value << 1) | (carryIn ? 1 : 0));
  setZN(value);
  return value;
}

u8 CPU::rorValue(u8 value) {
  const bool carryIn = get(Carry);
  set(Carry, (value & 0x01) != 0);
  value = static_cast<u8>((value >> 1) | (carryIn ? 0x80 : 0));
  setZN(value);
  return value;
}

int CPU::branch(bool condition) {
  const auto offset = static_cast<std::int8_t>(fetch());
  if (!condition) {
    return 2;
  }
  const u16 oldPc = pc_;
  pc_ = static_cast<u16>(pc_ + offset);
  return 3 + (((oldPc & 0xff00) != (pc_ & 0xff00)) ? 1 : 0);
}

void CPU::interrupt(u16 vector, bool brk) {
  push16(pc_);
  push(static_cast<u8>(status_ | Unused | (brk ? Break : 0)));
  set(InterruptDisable, true);
  pc_ = read16(vector);
}

int CPU::step() {
  bool crossed = false;
  const u8 opcode = fetch();

  switch (opcode) {
    case 0x00: pc_++; interrupt(0xfffe, true); return 7;
    case 0x01: a_ |= read(indx()); setZN(a_); return 6;
    case 0x05: a_ |= read(zp()); setZN(a_); return 3;
    case 0x06: { const u16 m = zp(); write(m, aslValue(read(m))); return 5; }
    case 0x08: push(static_cast<u8>(status_ | Break | Unused)); return 3;
    case 0x09: a_ |= fetch(); setZN(a_); return 2;
    case 0x0a: a_ = aslValue(a_); return 2;
    case 0x0d: a_ |= read(abs()); setZN(a_); return 4;
    case 0x0e: { const u16 m = abs(); write(m, aslValue(read(m))); return 6; }
    case 0x10: return branch(!get(Negative));
    case 0x11: a_ |= read(indy(crossed)); setZN(a_); return 5 + (crossed ? 1 : 0);
    case 0x15: a_ |= read(zpx()); setZN(a_); return 4;
    case 0x16: { const u16 m = zpx(); write(m, aslValue(read(m))); return 6; }
    case 0x18: set(Carry, false); return 2;
    case 0x19: a_ |= read(absy(crossed)); setZN(a_); return 4 + (crossed ? 1 : 0);
    case 0x1d: a_ |= read(absx(crossed)); setZN(a_); return 4 + (crossed ? 1 : 0);
    case 0x1e: { const u16 m = absx(crossed); write(m, aslValue(read(m))); return 7; }
    case 0x20: { const u16 target = abs(); push16(static_cast<u16>(pc_ - 1)); pc_ = target; return 6; }
    case 0x21: a_ &= read(indx()); setZN(a_); return 6;
    case 0x24: { const u8 v = read(zp()); set(Zero, (a_ & v) == 0); set(Overflow, (v & 0x40) != 0); set(Negative, (v & 0x80) != 0); return 3; }
    case 0x25: a_ &= read(zp()); setZN(a_); return 3;
    case 0x26: { const u16 m = zp(); write(m, rolValue(read(m))); return 5; }
    case 0x28: status_ = static_cast<u8>((pull() & ~Break) | Unused); return 4;
    case 0x29: a_ &= fetch(); setZN(a_); return 2;
    case 0x2a: a_ = rolValue(a_); return 2;
    case 0x2c: { const u8 v = read(abs()); set(Zero, (a_ & v) == 0); set(Overflow, (v & 0x40) != 0); set(Negative, (v & 0x80) != 0); return 4; }
    case 0x2d: a_ &= read(abs()); setZN(a_); return 4;
    case 0x2e: { const u16 m = abs(); write(m, rolValue(read(m))); return 6; }
    case 0x30: return branch(get(Negative));
    case 0x31: a_ &= read(indy(crossed)); setZN(a_); return 5 + (crossed ? 1 : 0);
    case 0x35: a_ &= read(zpx()); setZN(a_); return 4;
    case 0x36: { const u16 m = zpx(); write(m, rolValue(read(m))); return 6; }
    case 0x38: set(Carry, true); return 2;
    case 0x39: a_ &= read(absy(crossed)); setZN(a_); return 4 + (crossed ? 1 : 0);
    case 0x3d: a_ &= read(absx(crossed)); setZN(a_); return 4 + (crossed ? 1 : 0);
    case 0x3e: { const u16 m = absx(crossed); write(m, rolValue(read(m))); return 7; }
    case 0x40: status_ = static_cast<u8>((pull() & ~Break) | Unused); pc_ = pull16(); return 6;
    case 0x41: a_ ^= read(indx()); setZN(a_); return 6;
    case 0x45: a_ ^= read(zp()); setZN(a_); return 3;
    case 0x46: { const u16 m = zp(); write(m, lsrValue(read(m))); return 5; }
    case 0x48: push(a_); return 3;
    case 0x49: a_ ^= fetch(); setZN(a_); return 2;
    case 0x4a: a_ = lsrValue(a_); return 2;
    case 0x4c: pc_ = abs(); return 3;
    case 0x4d: a_ ^= read(abs()); setZN(a_); return 4;
    case 0x4e: { const u16 m = abs(); write(m, lsrValue(read(m))); return 6; }
    case 0x50: return branch(!get(Overflow));
    case 0x51: a_ ^= read(indy(crossed)); setZN(a_); return 5 + (crossed ? 1 : 0);
    case 0x55: a_ ^= read(zpx()); setZN(a_); return 4;
    case 0x56: { const u16 m = zpx(); write(m, lsrValue(read(m))); return 6; }
    case 0x58: set(InterruptDisable, false); return 2;
    case 0x59: a_ ^= read(absy(crossed)); setZN(a_); return 4 + (crossed ? 1 : 0);
    case 0x5d: a_ ^= read(absx(crossed)); setZN(a_); return 4 + (crossed ? 1 : 0);
    case 0x5e: { const u16 m = absx(crossed); write(m, lsrValue(read(m))); return 7; }
    case 0x60: pc_ = static_cast<u16>(pull16() + 1); return 6;
    case 0x61: adc(read(indx())); return 6;
    case 0x65: adc(read(zp())); return 3;
    case 0x66: { const u16 m = zp(); write(m, rorValue(read(m))); return 5; }
    case 0x68: a_ = pull(); setZN(a_); return 4;
    case 0x69: adc(fetch()); return 2;
    case 0x6a: a_ = rorValue(a_); return 2;
    case 0x6c: pc_ = read16Bug(abs()); return 5;
    case 0x6d: adc(read(abs())); return 4;
    case 0x6e: { const u16 m = abs(); write(m, rorValue(read(m))); return 6; }
    case 0x70: return branch(get(Overflow));
    case 0x71: adc(read(indy(crossed))); return 5 + (crossed ? 1 : 0);
    case 0x75: adc(read(zpx())); return 4;
    case 0x76: { const u16 m = zpx(); write(m, rorValue(read(m))); return 6; }
    case 0x78: set(InterruptDisable, true); return 2;
    case 0x79: adc(read(absy(crossed))); return 4 + (crossed ? 1 : 0);
    case 0x7d: adc(read(absx(crossed))); return 4 + (crossed ? 1 : 0);
    case 0x7e: { const u16 m = absx(crossed); write(m, rorValue(read(m))); return 7; }
    case 0x81: write(indx(), a_); return 6;
    case 0x84: write(zp(), y_); return 3;
    case 0x85: write(zp(), a_); return 3;
    case 0x86: write(zp(), x_); return 3;
    case 0x88: --y_; setZN(y_); return 2;
    case 0x8a: a_ = x_; setZN(a_); return 2;
    case 0x8c: write(abs(), y_); return 4;
    case 0x8d: write(abs(), a_); return 4;
    case 0x8e: write(abs(), x_); return 4;
    case 0x90: return branch(!get(Carry));
    case 0x91: write(indy(crossed), a_); return 6;
    case 0x94: write(zpx(), y_); return 4;
    case 0x95: write(zpx(), a_); return 4;
    case 0x96: write(zpy(), x_); return 4;
    case 0x98: a_ = y_; setZN(a_); return 2;
    case 0x99: write(absy(crossed), a_); return 5;
    case 0x9a: sp_ = x_; return 2;
    case 0x9d: write(absx(crossed), a_); return 5;
    case 0xa0: y_ = fetch(); setZN(y_); return 2;
    case 0xa1: a_ = read(indx()); setZN(a_); return 6;
    case 0xa2: x_ = fetch(); setZN(x_); return 2;
    case 0xa4: y_ = read(zp()); setZN(y_); return 3;
    case 0xa5: a_ = read(zp()); setZN(a_); return 3;
    case 0xa6: x_ = read(zp()); setZN(x_); return 3;
    case 0xa8: y_ = a_; setZN(y_); return 2;
    case 0xa9: a_ = fetch(); setZN(a_); return 2;
    case 0xaa: x_ = a_; setZN(x_); return 2;
    case 0xac: y_ = read(abs()); setZN(y_); return 4;
    case 0xad: a_ = read(abs()); setZN(a_); return 4;
    case 0xae: x_ = read(abs()); setZN(x_); return 4;
    case 0xb0: return branch(get(Carry));
    case 0xb1: a_ = read(indy(crossed)); setZN(a_); return 5 + (crossed ? 1 : 0);
    case 0xb4: y_ = read(zpx()); setZN(y_); return 4;
    case 0xb5: a_ = read(zpx()); setZN(a_); return 4;
    case 0xb6: x_ = read(zpy()); setZN(x_); return 4;
    case 0xb8: set(Overflow, false); return 2;
    case 0xb9: a_ = read(absy(crossed)); setZN(a_); return 4 + (crossed ? 1 : 0);
    case 0xba: x_ = sp_; setZN(x_); return 2;
    case 0xbc: y_ = read(absx(crossed)); setZN(y_); return 4 + (crossed ? 1 : 0);
    case 0xbd: a_ = read(absx(crossed)); setZN(a_); return 4 + (crossed ? 1 : 0);
    case 0xbe: x_ = read(absy(crossed)); setZN(x_); return 4 + (crossed ? 1 : 0);
    case 0xc0: compare(y_, fetch()); return 2;
    case 0xc1: compare(a_, read(indx())); return 6;
    case 0xc4: compare(y_, read(zp())); return 3;
    case 0xc5: compare(a_, read(zp())); return 3;
    case 0xc6: { const u16 m = zp(); const u8 v = static_cast<u8>(read(m) - 1); write(m, v); setZN(v); return 5; }
    case 0xc8: ++y_; setZN(y_); return 2;
    case 0xc9: compare(a_, fetch()); return 2;
    case 0xca: --x_; setZN(x_); return 2;
    case 0xcc: compare(y_, read(abs())); return 4;
    case 0xcd: compare(a_, read(abs())); return 4;
    case 0xce: { const u16 m = abs(); const u8 v = static_cast<u8>(read(m) - 1); write(m, v); setZN(v); return 6; }
    case 0xd0: return branch(!get(Zero));
    case 0xd1: compare(a_, read(indy(crossed))); return 5 + (crossed ? 1 : 0);
    case 0xd5: compare(a_, read(zpx())); return 4;
    case 0xd6: { const u16 m = zpx(); const u8 v = static_cast<u8>(read(m) - 1); write(m, v); setZN(v); return 6; }
    case 0xd8: set(Decimal, false); return 2;
    case 0xd9: compare(a_, read(absy(crossed))); return 4 + (crossed ? 1 : 0);
    case 0xdd: compare(a_, read(absx(crossed))); return 4 + (crossed ? 1 : 0);
    case 0xde: { const u16 m = absx(crossed); const u8 v = static_cast<u8>(read(m) - 1); write(m, v); setZN(v); return 7; }
    case 0xe0: compare(x_, fetch()); return 2;
    case 0xe1: sbc(read(indx())); return 6;
    case 0xe4: compare(x_, read(zp())); return 3;
    case 0xe5: sbc(read(zp())); return 3;
    case 0xe6: { const u16 m = zp(); const u8 v = static_cast<u8>(read(m) + 1); write(m, v); setZN(v); return 5; }
    case 0xe8: ++x_; setZN(x_); return 2;
    case 0xe9: sbc(fetch()); return 2;
    case 0xea: return 2;
    case 0xeb: sbc(fetch()); return 2;
    case 0xec: compare(x_, read(abs())); return 4;
    case 0xed: sbc(read(abs())); return 4;
    case 0xee: { const u16 m = abs(); const u8 v = static_cast<u8>(read(m) + 1); write(m, v); setZN(v); return 6; }
    case 0xf0: return branch(get(Zero));
    case 0xf1: sbc(read(indy(crossed))); return 5 + (crossed ? 1 : 0);
    case 0xf5: sbc(read(zpx())); return 4;
    case 0xf6: { const u16 m = zpx(); const u8 v = static_cast<u8>(read(m) + 1); write(m, v); setZN(v); return 6; }
    case 0xf8: set(Decimal, true); return 2;
    case 0xf9: sbc(read(absy(crossed))); return 4 + (crossed ? 1 : 0);
    case 0xfd: sbc(read(absx(crossed))); return 4 + (crossed ? 1 : 0);
    case 0xfe: { const u16 m = absx(crossed); const u8 v = static_cast<u8>(read(m) + 1); write(m, v); setZN(v); return 7; }
    default:
      return 2;
  }
}
