#pragma once
#include <memory>
#include <string>
namespace tw {
// Owns only temporary sizing/style changes to the verified terminal host.
class TerminalWindow {
 public:
  TerminalWindow();
  ~TerminalWindow();
  bool enter(std::string& error);
  bool drawer(bool open, std::string& error);
  void leave();
  // Returns false if the host/active tab changed; normal view must resume.
  bool maintain();
 private:
  struct Impl;
  std::unique_ptr<Impl> impl_;
};
}  // namespace tw
