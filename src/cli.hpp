#pragma once

#include "pie_window.hpp"

namespace bui_pie {

struct CliOptions {
  bool list = false;
  bool chooser = false;
  bool indicator = false;
  std::string command;
  std::string interval = "2s";
  int interval_ms = 2000;
  PieOptions pie;
};

int parse_cli(int argc, char** argv, CliOptions* out);
bool parse_duration_ms(const std::string& value, int* out_ms);

}
