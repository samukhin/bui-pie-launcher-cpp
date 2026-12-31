#include "test_support.hpp"
#include "wayland_compat.hpp"

using namespace bui_pie;
using test::check;

void test_text_util()
{
  check(lowercase_utf8("ТЕРМИНАЛ") == "терминал", "UTF-8 lowercase handles Cyrillic");
  check(lowercase_utf8("AbC") == "abc", "UTF-8 lowercase handles ASCII");
  check(strip_controls("A\tB\x01" "C") == "ABC", "strip_controls removes control bytes");
  check(truncate_utf8("абв", 2) == "аб...", "truncate_utf8 counts codepoints");
  check(prev_codepoint("аб", 4) == 2, "prev_codepoint walks back one UTF-8 codepoint");
  check(is_printable_text("ok"), "is_printable_text accepts text");
  check(!is_printable_text("a\nb"), "is_printable_text rejects control text");
}

void test_core()
{
  const std::string lock_path = "/tmp/bui-pie-launcher-cpp-test.lock";
  std::remove(lock_path.c_str());
  InstanceLock first;
  InstanceLock second;
  check(first.acquire(lock_path), "first instance acquires lock");
  check(!second.acquire(lock_path), "second instance is rejected while first runs");
  first.release();
  check(second.acquire(lock_path), "lock can be acquired again after release");
  check(is_mono_icon("LOOP_BACK"), "back icon is in the monochrome whitelist");
  check(is_mono_icon("PLUS"), "more icon is in the monochrome whitelist");
  check(wayland_clamp_global_version("wl_compositor", 6) == 5,
        "wl_compositor v6 is clamped for BUI scale fallback");
  check(wayland_clamp_global_version("wl_compositor", 7) == 5,
        "newer wl_compositor versions are clamped to v5");
  check(wayland_clamp_global_version("wl_compositor", 5) == 5,
        "wl_compositor v5 is preserved");
  check(wayland_clamp_global_version("wl_output", 6) == 6,
        "other globals keep their versions");
  check(wayland_clamp_global_version(nullptr, 6) == 6,
        "null interface keeps the version");
  check(!signal_running_instance(""), "empty pid is rejected");
  check(!signal_running_instance("abc"), "non-numeric pid is rejected");
  check(!signal_running_instance("12x"), "trailing garbage pid is rejected");
  check(!signal_running_instance("0"), "pid zero is rejected");
  check(!signal_running_instance("1"), "pid one is rejected");
  check(!signal_running_instance("-7"), "negative pid is rejected");
  check(!signal_running_instance(std::to_string(static_cast<long>(::getpid()))),
        "own pid is rejected");
  check(!signal_running_instance("999999999"), "nonexistent pid is rejected");
  const pid_t wrong = test::spawn_named_child("");
  check(wrong > 0, "non-launcher child started");
  if (wrong > 0) {
    check(!signal_running_instance(std::to_string(static_cast<long>(wrong))),
          "non-launcher process is not signaled");
    std::this_thread::sleep_for(std::chrono::milliseconds(30));
    check(::kill(wrong, 0) == 0, "non-launcher process stays alive");
    test::terminate_child(wrong);
  }
  const pid_t launcher = test::spawn_named_child("bui-pie-launcher");
  check(launcher > 0, "launcher-named child started");
  if (launcher > 0) {
    check(signal_running_instance(std::to_string(static_cast<long>(launcher))),
          "SIGUSR1 is sent to launcher process");
    check(test::wait_child_success(launcher),
          "launcher child receives SIGUSR1");
    check(!signal_running_instance(std::to_string(static_cast<long>(launcher))),
          "stale pid is rejected after process exit");
  }
  pie_apply_theme("light");
  float bg[4] = {};
  float fill[4] = {};
  float text[4] = {};
  check(std::strcmp(BK_theme_mode(), "light") == 0, "light theme mode applied");
  check(BK_theme_color("pie_menu.background", bg) && bg[0] > 0.7f &&
            bg[1] > 0.7f && bg[2] > 0.7f,
        "light theme pie branches have a light background");
  check(BK_theme_color("pie_menu.fill", fill) && fill[0] > 0.5f &&
            fill[1] > 0.5f && fill[2] > 0.5f,
        "light theme hovered pie branches stay light");
  check(BK_theme_color("pie_menu.text", text) && text[0] < 0.3f &&
            text[1] < 0.3f && text[2] < 0.3f,
        "light theme pie text is dark on light branches");
  pie_apply_theme("dark");
  BK_theme_color("pie_menu.background", bg);
  check(bg[0] < 0.2f && bg[1] < 0.2f && bg[2] < 0.2f,
        "dark theme pie branches stay dark");
}
