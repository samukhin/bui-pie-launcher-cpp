#include <cstdio>
#include <exception>
#include <iostream>
#include <string>
#include <utility>
#include <vector>

#include "catalog.hpp"
#include "chooser.hpp"
#include "cli.hpp"
#include "desktop.hpp"
#include "indicator.hpp"
#include "instance.hpp"
#include "ui.hpp"

namespace {

int print_listing()
{
  using namespace bui_pie;
  const std::vector<DesktopApp> apps = load_applications();
  const std::vector<Category> categories = build_categories(apps);
  std::printf("Discovered applications: %zu\n", apps.size());
  for (const Category& category : select_root_categories(categories)) {
    std::printf("  %s (%zu):\n", category.label.c_str(), category.apps.size());
    for (const DesktopApp& app : category.apps) {
      std::string command;
      try {
        command = shell_join(build_launch_argv(app));
      }
      catch (const std::exception& exc) {
        command = shell_join(app.exec_argv) + "  [cannot launch: " + exc.what() + "]";
      }
      const std::string suffix = app.terminal ? " [terminal]" : "";
      std::printf("    %s  ->  %s%s  [icon=%s]\n", app.name.c_str(), command.c_str(),
                  suffix.c_str(), app_icon_for(app, category_key_for(app)).c_str());
    }
  }
  std::printf("  All Apps:\n");
  for (const DesktopApp& app : apps) {
    std::printf("    %s\n", app.name.c_str());
  }
  return 0;
}

}

int main(int argc, char** argv)
{
  bui_pie::CliOptions cli;
  const int cli_result = bui_pie::parse_cli(argc, argv, &cli);
  if (cli_result >= 0) {
    return cli_result;
  }

  if (cli.list) {
    try {
      return print_listing();
    }
    catch (const std::exception& exc) {
      std::fprintf(stderr, "bui-pie-launcher: failed to scan applications: %s\n", exc.what());
      return 1;
    }
  }

  bui_pie::InstanceLock instance_lock;
  std::string holder_pid;
  const std::string lock_path =
      cli.indicator ? bui_pie::indicator_lock_path() : bui_pie::default_lock_path();
  if (!instance_lock.acquire(lock_path, &holder_pid)) {
    if (cli.indicator) {
      return bui_pie::handle_indicator_conflict(holder_pid, cli.pie.debug);
    }
    return bui_pie::handle_instance_conflict(cli.chooser, holder_pid, cli.pie.debug);
  }

  if (cli.chooser) {
    try {
      std::vector<std::string> lines;
      std::string line;
      while (std::getline(std::cin, line)) {
        if (!line.empty()) {
          lines.push_back(std::move(line));
        }
      }
      if (std::cin.bad()) {
        std::fprintf(stderr, "bui-pie-launcher: failed to read chooser input\n");
        return 1;
      }
      bui_pie::Chooser chooser_program(std::move(lines), cli.pie);
      if (!chooser_program.run()) {
        return 1;
      }
      const std::string& selected = chooser_program.selected_line();
      if (std::fwrite(selected.data(), 1, selected.size(), stdout) != selected.size() ||
          std::fputc('\n', stdout) == EOF || std::fflush(stdout) != 0) {
        return 1;
      }
      return 0;
    }
    catch (const std::exception& exc) {
      std::fprintf(stderr, "bui-pie-launcher: %s\n", exc.what());
      return 1;
    }
  }

  if (cli.indicator) {
    try {
      std::vector<bui_pie::DesktopApp> apps = bui_pie::load_applications();
      bui_pie::IndicatorOptions options;
      options.pie = cli.pie;
      options.command = cli.command;
      options.interval_ms = cli.interval_ms;
      bui_pie::Indicator indicator(std::move(apps), std::move(options));
      indicator.run();
    }
    catch (const std::exception& exc) {
      std::fprintf(stderr, "bui-pie-launcher: %s\n", exc.what());
      return 1;
    }
    return 0;
  }

  try {
    std::vector<bui_pie::DesktopApp> apps = bui_pie::load_applications();
    bui_pie::Launcher launcher(std::move(apps), cli.pie);
    launcher.run();
  }
  catch (const std::exception& exc) {
    std::fprintf(stderr, "bui-pie-launcher: %s\n", exc.what());
    return 1;
  }
  return 0;
}
