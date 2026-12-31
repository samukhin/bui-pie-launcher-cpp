#pragma once

#include <cerrno>
#include <chrono>
#include <csignal>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <deque>
#include <list>
#include <string>
#include <sys/prctl.h>
#include <sys/wait.h>
#include <thread>
#include <unistd.h>
#include <vector>

#include "BUI_kit.h"
#include "catalog.hpp"
#include "desktop.hpp"
#include "instance.hpp"
#include "pie_ui.hpp"
#include "text_util.hpp"

#define private public
#define protected public
#include "chooser.hpp"
#include "indicator.hpp"
#include "ui.hpp"
#undef protected
#undef private

#include "cli.hpp"

namespace test {

inline int failures = 0;

inline void check(bool cond, const char* what)
{
  if (!cond) {
    std::fprintf(stderr, "FAIL: %s\n", what);
    ++failures;
  }
}

inline bui_pie::DesktopApp make_app(const std::string& name,
                                    const std::string& probe = "/tmp/bui-pie-launcher-cpp-probe")
{
  bui_pie::DesktopApp app;
  app.desktop_id = name + ".desktop";
  app.name = name;
  app.exec_argv = {"/bin/sh", "-c", "printf launched > " + probe};
  app.icon = "";
  app.path = "/tmp/" + name + ".desktop";
  return app;
}

inline void open_launcher(bui_pie::Launcher& l,
                          int x = 100, int y = 100, int w = 640, int h = 480)
{
  l.init_ui();
  BK_configure(l.ctx_, w, h);
  l.open_menu(x, y, w, h);
}

inline void open_chooser(bui_pie::Chooser& c, int x, int y, int w, int h)
{
  c.init_ui();
  BK_configure(c.ctx_, w, h);
  c.open_menu(x, y, w, h);
}

inline void open_chooser(bui_pie::Chooser& c)
{
  open_chooser(c, 320, 240, 640, 480);
}

inline void open_indicator(bui_pie::Indicator& ind,
                           int x = 320, int y = 240, int w = 640, int h = 480)
{
  ind.init_ui();
  BK_configure(ind.ctx_, w, h);
  ind.open_menu(x, y, w, h);
}

inline bool pie_rows_inside(BKContext* ctx, int w, int h)
{
  BKNode* pie = BK_popup(ctx, 0);
  if (!pie) {
    return false;
  }
  const int count = BK_menu_row_count(pie);
  for (int i = 0; i < count; ++i) {
    int rect[4] = {};
    BK_menu_row_rect(pie, i, rect);
    if (rect[0] < 0 || rect[1] < 0 || rect[0] + rect[2] > w ||
        rect[1] + rect[3] > h) {
      return false;
    }
  }
  return true;
}

inline bool wait_file(const std::string& path)
{
  for (int i = 0; i < 100; ++i) {
    if (std::FILE* f = std::fopen(path.c_str(), "r")) {
      std::fclose(f);
      return true;
    }
    std::this_thread::sleep_for(std::chrono::milliseconds(10));
  }
  return false;
}

inline void test_sigusr1_exit(int)
{
  ::_exit(0);
}

inline pid_t spawn_named_child(const char* name)
{
  int fds[2] = {-1, -1};
  if (::pipe(fds) != 0) {
    return -1;
  }
  const pid_t pid = ::fork();
  if (pid < 0) {
    ::close(fds[0]);
    ::close(fds[1]);
    return -1;
  }
  if (pid == 0) {
    ::close(fds[0]);
    if (name && *name) {
      ::prctl(PR_SET_NAME, name, 0, 0, 0);
    }
    struct sigaction action{};
    action.sa_handler = &test_sigusr1_exit;
    sigemptyset(&action.sa_mask);
    action.sa_flags = 0;
    ::sigaction(SIGUSR1, &action, nullptr);
    ::alarm(5);
    const char ready = '1';
    const ssize_t written = ::write(fds[1], &ready, 1);
    (void)written;
    ::close(fds[1]);
    for (;;) {
      ::pause();
    }
  }
  ::close(fds[1]);
  char ready = 0;
  ssize_t n = 0;
  do {
    n = ::read(fds[0], &ready, 1);
  } while (n < 0 && errno == EINTR);
  ::close(fds[0]);
  return pid;
}

inline bool wait_child_success(pid_t pid)
{
  for (int i = 0; i < 400; ++i) {
    int status = 0;
    const pid_t result = ::waitpid(pid, &status, WNOHANG);
    if (result == pid) {
      return WIFEXITED(status) && WEXITSTATUS(status) == 0;
    }
    if (result < 0) {
      return false;
    }
    std::this_thread::sleep_for(std::chrono::milliseconds(5));
  }
  ::kill(pid, SIGKILL);
  int status = 0;
  ::waitpid(pid, &status, 0);
  return false;
}

inline void terminate_child(pid_t pid)
{
  if (pid > 0) {
    ::kill(pid, SIGKILL);
    int status = 0;
    ::waitpid(pid, &status, 0);
  }
}

}

void test_text_util();
void test_core();
void test_launcher();
void test_chooser();
void test_cli();
void test_indicator();
void test_boundaries();
