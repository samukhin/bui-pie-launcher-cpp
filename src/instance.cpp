#include "instance.hpp"

#include <cerrno>
#include <csignal>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <fcntl.h>
#include <limits>
#include <sys/file.h>
#include <sys/stat.h>
#include <unistd.h>
#include <utility>

namespace bui_pie {

namespace {

bool read_proc_file(const std::string& path, std::string* out)
{
  const int fd = ::open(path.c_str(), O_RDONLY | O_CLOEXEC);
  if (fd < 0) {
    return false;
  }
  char buf[4096];
  std::string data;
  for (;;) {
    const ssize_t n = ::read(fd, buf, sizeof(buf));
    if (n > 0) {
      data.append(buf, static_cast<size_t>(n));
      if (data.size() >= 8192) {
        break;
      }
      continue;
    }
    if (n < 0 && errno == EINTR) {
      continue;
    }
    break;
  }
  ::close(fd);
  *out = std::move(data);
  return true;
}

bool is_launcher_name(const std::string& name)
{
  if (name.empty()) {
    return false;
  }
  static constexpr const char* kLauncher = "bui-pie-launcher";
  if (name == kLauncher || name == "bui-pie-launcher-static") {
    return true;
  }
  const size_t limit = std::strlen(kLauncher);
  return name.size() >= 15 && name.size() <= limit &&
         std::strncmp(kLauncher, name.c_str(), name.size()) == 0;
}

bool process_is_same_user(pid_t pid)
{
  std::string status;
  if (!read_proc_file("/proc/" + std::to_string(static_cast<long>(pid)) + "/status", &status)) {
    return false;
  }
  const size_t pos = status.find("\nUid:");
  const size_t start = pos == std::string::npos
                           ? (status.rfind("Uid:", 0) == 0 ? 0 : std::string::npos)
                           : pos + 1;
  if (start == std::string::npos) {
    return false;
  }
  long ruid = -1;
  long euid = -1;
  if (std::sscanf(status.c_str() + start, "Uid:\t%ld\t%ld", &ruid, &euid) != 2) {
    return false;
  }
  return ruid == static_cast<long>(::getuid()) && euid == static_cast<long>(::geteuid());
}

bool process_is_launcher(pid_t pid)
{
  const std::string base = "/proc/" + std::to_string(static_cast<long>(pid));
  std::string comm;
  if (read_proc_file(base + "/comm", &comm)) {
    while (!comm.empty() && (comm.back() == '\n' || comm.back() == '\r' ||
                             comm.back() == ' ' || comm.back() == '\t')) {
      comm.pop_back();
    }
    if (is_launcher_name(comm)) {
      return true;
    }
  }
  std::string cmdline;
  if (!read_proc_file(base + "/cmdline", &cmdline) || cmdline.empty()) {
    return false;
  }
  const std::string argv0 = cmdline.substr(0, cmdline.find('\0'));
  const size_t slash = argv0.rfind('/');
  const std::string basename = slash == std::string::npos ? argv0 : argv0.substr(slash + 1);
  return is_launcher_name(basename);
}

}

InstanceLock::~InstanceLock()
{
  release();
}

void InstanceLock::release()
{
  if (fd_ >= 0) {
    ::close(fd_);
    fd_ = -1;
  }
}

bool InstanceLock::acquire(const std::string& path, std::string* holder_pid)
{
  release();
  const int fd = ::open(path.c_str(), O_CREAT | O_RDWR | O_CLOEXEC, 0600);
  if (fd < 0) {
    return false;
  }
  if (::flock(fd, LOCK_EX | LOCK_NB) != 0) {
    if (holder_pid) {
      char buf[64] = {};
      const ssize_t n = ::read(fd, buf, sizeof(buf) - 1);
      if (n > 0) {
        buf[n] = '\0';
        char* end = nullptr;
        const long pid = std::strtol(buf, &end, 10);
        if (end != buf && pid > 0) {
          *holder_pid = std::to_string(pid);
        }
      }
    }
    ::close(fd);
    return false;
  }

  const std::string pid = std::to_string(static_cast<long>(::getpid())) + "\n";
  if (::ftruncate(fd, 0) == 0) {
    const ssize_t written = ::write(fd, pid.data(), pid.size());
    (void)written;
  }
  fd_ = fd;
  return true;
}

std::string default_lock_path()
{
  const char* runtime = std::getenv("XDG_RUNTIME_DIR");
  if (runtime && *runtime) {
    return std::string(runtime) + "/bui-pie-launcher.lock";
  }
  return "/tmp/bui-pie-launcher-" + std::to_string(static_cast<long>(::getuid())) + ".lock";
}

std::string indicator_lock_path()
{
  const char* runtime = std::getenv("XDG_RUNTIME_DIR");
  if (runtime && *runtime) {
    return std::string(runtime) + "/bui-pie-launcher-indicator.lock";
  }
  return "/tmp/bui-pie-launcher-" + std::to_string(static_cast<long>(::getuid())) +
         "-indicator.lock";
}

bool signal_running_instance(const std::string& holder_pid)
{
  if (holder_pid.empty()) {
    return false;
  }
  const size_t first = holder_pid.find_first_not_of(" \t\r\n");
  const size_t last = holder_pid.find_last_not_of(" \t\r\n");
  if (first == std::string::npos) {
    return false;
  }
  const std::string trimmed = holder_pid.substr(first, last - first + 1);
  errno = 0;
  char* end = nullptr;
  const long value = std::strtol(trimmed.c_str(), &end, 10);
  if (errno != 0 || end == trimmed.c_str() || *end != '\0') {
    return false;
  }
  if (value <= 1 || value > static_cast<long>(std::numeric_limits<pid_t>::max())) {
    return false;
  }
  const pid_t pid = static_cast<pid_t>(value);
  if (pid == ::getpid()) {
    return false;
  }
  struct stat proc_st{};
  const bool have_proc = ::stat("/proc", &proc_st) == 0 && S_ISDIR(proc_st.st_mode);
  if (have_proc) {
    if (!process_is_same_user(pid) || !process_is_launcher(pid)) {
      return false;
    }
  }
  return ::kill(pid, SIGUSR1) == 0;
}

int handle_instance_conflict(bool chooser, const std::string& holder_pid, bool debug)
{
  if (debug) {
    if (holder_pid.empty()) {
      std::fprintf(stderr, "[bui-pie-launcher] another instance is already running\n");
    }
    else {
      std::fprintf(stderr,
                   "[bui-pie-launcher] another instance is already running (pid %s)\n",
                   holder_pid.c_str());
    }
  }
  if (chooser) {
    return 1;
  }
  if (!holder_pid.empty()) {
    if (signal_running_instance(holder_pid)) {
      if (debug) {
        std::fprintf(stderr, "[bui-pie-launcher] sent SIGUSR1 to running instance (pid %s)\n",
                     holder_pid.c_str());
      }
    }
    else if (debug) {
      std::fprintf(stderr, "[bui-pie-launcher] could not signal running instance (pid %s)\n",
                   holder_pid.c_str());
    }
  }
  return 0;
}

int handle_indicator_conflict(const std::string& holder_pid, bool debug)
{
  if (debug) {
    if (holder_pid.empty()) {
      std::fprintf(stderr, "[bui-pie-launcher] an indicator instance is already running\n");
    }
    else {
      std::fprintf(stderr,
                   "[bui-pie-launcher] an indicator instance is already running (pid %s)\n",
                   holder_pid.c_str());
    }
  }
  return 1;
}

}
