#include "test_support.hpp"

using namespace bui_pie;
using test::check;

void test_cli()
{
  unsetenv("BUI_PIE_LAUNCHER_THEME");
  {
    char p0[] = "bui-pie-launcher";
    char p1[] = "--chooser";
    char p2[] = "--center";
    char p3[] = "--debug";
    char p4[] = "--theme=light";
    char* argv[] = {p0, p1, p2, p3, p4};
    CliOptions opts;
    check(parse_cli(5, argv, &opts) == -1, "cli parses runnable arguments");
    check(opts.chooser && !opts.list && opts.pie.center && opts.pie.debug &&
              opts.pie.theme == "light",
          "cli stores chooser and pie options");
  }
  {
    char p0[] = "bui-pie-launcher";
    char p1[] = "--list";
    char p2[] = "--theme";
    char p3[] = "dark";
    char* argv[] = {p0, p1, p2, p3};
    CliOptions opts;
    opts.pie.theme = "light";
    check(parse_cli(4, argv, &opts) == -1 && opts.list && opts.pie.theme == "dark",
          "cli parses list mode and separate theme value");
  }
  {
    char p0[] = "bui-pie-launcher";
    char p1[] = "--theme";
    char p2[] = "neon";
    char* argv[] = {p0, p1, p2};
    CliOptions opts;
    check(parse_cli(3, argv, &opts) == 2, "cli rejects invalid theme");
  }
  setenv("BUI_PIE_LAUNCHER_THEME", "light", 1);
  {
    char p0[] = "bui-pie-launcher";
    char* argv[] = {p0};
    CliOptions opts;
    check(parse_cli(1, argv, &opts) == -1 && opts.pie.theme == "light",
          "cli reads theme from environment");
  }
  unsetenv("BUI_PIE_LAUNCHER_THEME");
}
