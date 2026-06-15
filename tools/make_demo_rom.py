#!/usr/bin/env python3
from pathlib import Path


class Assembler:
    def __init__(self, origin):
        self.origin = origin
        self.code = bytearray()
        self.labels = {}
        self.fixups = []

    @property
    def pc(self):
        return self.origin + len(self.code)

    def label(self, name):
        self.labels[name] = self.pc

    def emit(self, *values):
        self.code.extend(values)

    def abs_label(self, opcode, name):
        self.emit(opcode)
        self.fixups.append((len(self.code), name, "abs"))
        self.emit(0x00, 0x00)

    def branch(self, opcode, name):
        self.emit(opcode)
        self.fixups.append((len(self.code), name, "rel"))
        self.emit(0x00)

    def finish(self):
        for offset, name, kind in self.fixups:
            target = self.labels[name]
            if kind == "abs":
                self.code[offset] = target & 0xff
                self.code[offset + 1] = target >> 8
            else:
                next_pc = self.origin + offset + 1
                rel = target - next_pc
                if rel < -128 or rel > 127:
                    raise ValueError(f"Branch to {name} is out of range")
                self.code[offset] = rel & 0xff
        return bytes(self.code)


def build_prg():
    asm = Assembler(0x8000)

    asm.emit(0x78)                    # sei
    asm.emit(0xd8)                    # cld
    asm.emit(0xa2, 0x40)              # ldx #$40
    asm.emit(0x8e, 0x17, 0x40)        # stx $4017
    asm.emit(0xa2, 0xff)              # ldx #$ff
    asm.emit(0x9a)                    # txs
    asm.emit(0xe8)                    # inx -> 0
    asm.emit(0x8e, 0x00, 0x20)        # stx $2000
    asm.emit(0x8e, 0x01, 0x20)        # stx $2001
    asm.emit(0x2c, 0x02, 0x20)        # bit $2002

    asm.label("wait_vblank")
    asm.emit(0x2c, 0x02, 0x20)        # bit $2002
    asm.branch(0x10, "wait_vblank")   # bpl wait_vblank

    asm.emit(0xa9, 0x3f)              # lda #$3f
    asm.emit(0x8d, 0x06, 0x20)        # sta $2006
    asm.emit(0xa9, 0x00)              # lda #$00
    asm.emit(0x8d, 0x06, 0x20)        # sta $2006
    asm.emit(0xa2, 0x00)              # ldx #$00

    asm.label("palette_loop")
    asm.abs_label(0xbd, "palette")    # lda palette,x
    asm.emit(0x8d, 0x07, 0x20)        # sta $2007
    asm.emit(0xe8)                    # inx
    asm.emit(0xe0, 0x20)              # cpx #$20
    asm.branch(0xd0, "palette_loop")  # bne palette_loop

    asm.emit(0xa9, 0x20)              # lda #$20
    asm.emit(0x8d, 0x06, 0x20)        # sta $2006
    asm.emit(0xa9, 0x00)              # lda #$00
    asm.emit(0x8d, 0x06, 0x20)        # sta $2006
    asm.emit(0xa9, 0x01)              # lda #$01

    for page in range(4):
        asm.emit(0xa2, 0x00)          # ldx #$00
        asm.label(f"nametable_page_{page}")
        asm.emit(0x8d, 0x07, 0x20)    # sta $2007
        asm.emit(0xe8)                # inx
        asm.branch(0xd0, f"nametable_page_{page}")

    asm.emit(0xa9, 0x00)              # lda #$00
    asm.emit(0x8d, 0x05, 0x20)        # sta $2005
    asm.emit(0x8d, 0x05, 0x20)        # sta $2005
    asm.emit(0x8d, 0x00, 0x20)        # sta $2000
    asm.emit(0xa9, 0x1e)              # lda #$1e
    asm.emit(0x8d, 0x01, 0x20)        # sta $2001

    asm.label("forever")
    asm.abs_label(0x4c, "forever")    # jmp forever

    asm.label("palette")
    asm.emit(
        0x0f, 0x21, 0x27, 0x30,
        0x0f, 0x16, 0x2a, 0x30,
        0x0f, 0x12, 0x24, 0x30,
        0x0f, 0x18, 0x28, 0x30,
        0x0f, 0x21, 0x27, 0x30,
        0x0f, 0x16, 0x2a, 0x30,
        0x0f, 0x12, 0x24, 0x30,
        0x0f, 0x18, 0x28, 0x30,
    )

    prg = bytearray([0xea] * 0x4000)
    code = asm.finish()
    prg[:len(code)] = code
    prg[0x3ffa:0x4000] = bytes([
        0x00, 0x80,  # NMI
        0x00, 0x80,  # Reset
        0x00, 0x80,  # IRQ/BRK
    ])
    return bytes(prg)


def build_chr():
    chr_rom = bytearray(0x2000)
    low = [0b10101010, 0b01010101, 0b11110000, 0b00001111,
           0b10101010, 0b01010101, 0b11110000, 0b00001111]
    high = [0b11001100, 0b00110011, 0b11001100, 0b00110011,
            0b11110000, 0b00001111, 0b10101010, 0b01010101]
    tile_offset = 16
    chr_rom[tile_offset:tile_offset + 8] = bytes(low)
    chr_rom[tile_offset + 8:tile_offset + 16] = bytes(high)
    return bytes(chr_rom)


def main():
    output = Path("roms/demo.nes")
    output.parent.mkdir(exist_ok=True)
    header = bytearray(b"NES\x1a")
    header.extend([1, 1, 0, 0])
    header.extend([0] * 8)
    output.write_bytes(bytes(header) + build_prg() + build_chr())
    print(output)


if __name__ == "__main__":
    main()
