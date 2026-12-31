#include "test_support.hpp"

int main()
{
  BK_set_animations(0);
  test_text_util();
  test_core();
  test_launcher();
  test_chooser();
  test_cli();
  test_indicator();
  test_boundaries();
  if (test::failures == 0) {
    std::printf("all C++ UI checks passed\n");
  }
  return test::failures == 0 ? 0 : 1;
}
