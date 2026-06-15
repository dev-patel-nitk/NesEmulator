#include "nes.hpp"

#include <exception>
#include <iostream>
#include <string>

namespace {
void printUsage(const char* program) {
  std::cout
      << "Usage: " << program << " ROM.nes [--frames N] [--dump frame.ppm] [--info]\n\n"
      << "Runs a Mapper 0 / NROM iNES ROM and optionally dumps the last frame.\n";
}

int parsePositiveInt(const std::string& value, const std::string& option) {
  try {
    const int parsed = std::stoi(value);
    if (parsed <= 0) {
      throw std::runtime_error("");
    }
    return parsed;
  } catch (...) {
    throw std::runtime_error(option + " expects a positive integer.");
  }
}
}

int main(int argc, char** argv) {
  if (argc < 2) {
    printUsage(argv[0]);
    return 1;
  }

  std::string romPath;
  std::string dumpPath;
  int frames = 1;
  bool infoOnly = false;

  for (int i = 1; i < argc; ++i) {
    const std::string arg = argv[i];
    if (arg == "--help" || arg == "-h") {
      printUsage(argv[0]);
      return 0;
    }
    if (arg == "--frames") {
      if (++i >= argc) {
        std::cerr << "--frames requires a value.\n";
        return 1;
      }
      frames = parsePositiveInt(argv[i], "--frames");
      continue;
    }
    if (arg == "--dump") {
      if (++i >= argc) {
        std::cerr << "--dump requires a path.\n";
        return 1;
      }
      dumpPath = argv[i];
      continue;
    }
    if (arg == "--info") {
      infoOnly = true;
      continue;
    }
    if (!romPath.empty()) {
      std::cerr << "Unexpected argument: " << arg << "\n";
      return 1;
    }
    romPath = arg;
  }

  if (romPath.empty()) {
    std::cerr << "No ROM path provided.\n";
    return 1;
  }

  try {
    auto cartridge = Cartridge::load(romPath);
    std::cout << "Loaded ROM\n"
              << "  Mapper: " << cartridge.mapper() << "\n"
              << "  PRG banks: " << cartridge.prgBanks() << "\n"
              << "  CHR banks: " << cartridge.chrBanks()
              << (cartridge.usesChrRam() ? " (CHR RAM)" : "") << "\n"
              << "  Mirroring: " << cartridge.mirroringName() << "\n";

    if (infoOnly) {
      return 0;
    }

    NES nes(std::move(cartridge));
    for (int i = 0; i < frames; ++i) {
      nes.runFrame();
    }

    if (!dumpPath.empty()) {
      nes.saveFramePPM(dumpPath);
      std::cout << "Wrote " << dumpPath << "\n";
    } else {
      std::cout << "Ran " << frames << " frame(s).\n";
    }
  } catch (const std::exception& error) {
    std::cerr << "Error: " << error.what() << "\n";
    return 1;
  }

  return 0;
}
