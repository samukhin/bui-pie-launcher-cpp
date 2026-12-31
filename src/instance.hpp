#pragma once

#include <string>

namespace bui_pie {


class InstanceLock {
 public:
  InstanceLock() = default;
  ~InstanceLock();

  InstanceLock(const InstanceLock&) = delete;
  InstanceLock& operator=(const InstanceLock&) = delete;


  bool acquire(const std::string& path, std::string* holder_pid = nullptr);
  bool held() const { return fd_ >= 0; }
  void release();

 private:
  int fd_ = -1;
};

std::string default_lock_path();
std::string indicator_lock_path();

bool signal_running_instance(const std::string& holder_pid);
int handle_instance_conflict(bool chooser, const std::string& holder_pid, bool debug);
int handle_indicator_conflict(const std::string& holder_pid, bool debug);

}
