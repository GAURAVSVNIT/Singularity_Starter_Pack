// Reads "--name value" pairs from the command line.
#pragma once

#include <stdexcept>
#include <string>

inline std::string argument(int argc, char** argv, const std::string& name) {
  for (int i = 1; i + 1 < argc; ++i) {
    if (argv[i] == "--" + name) return argv[i + 1];
  }
  throw std::runtime_error("missing --" + name);
}
