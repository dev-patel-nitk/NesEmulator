# NES Emulator

A small C++17 Nintendo Entertainment System emulator project.

This first version is dependency-free and runs from the command line. It loads
iNES ROM files, emulates the CPU/PPU/bus for Mapper 0 / NROM and Mapper 4 / MMC3
cartridges, and can dump the rendered framebuffer to a `.ppm` image.

## Build

```sh
cmake -S . -B build
cmake --build build
```

## Run

```sh
./build/nesemu path/to/game.nes --frames 1 --dump frame.ppm
```

The generated `frame.ppm` can be opened by Preview on macOS and most image
viewers.

On macOS, build also creates a playable window frontend:

```sh
./build/nesplay path/to/game.nes
```

Controls are arrow keys for the D-pad, `X` for A, `Z` for B, Enter for Start,
and Space for Select.

## Current Scope

- iNES ROM parser
- Mapper 0 / NROM and Mapper 4 / MMC3 cartridge support
- 6502 CPU official opcode implementation
- Basic PPU background/sprite renderer
- Controller register plumbing
- CLI runner with frame dumping

Audio, a live window frontend, save states, and extra cartridge mappers are good
next steps.
