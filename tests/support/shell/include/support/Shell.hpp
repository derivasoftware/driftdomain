#pragma once
// A command run by the system's shell, on Linux and on Windows alike (DS-1370). A command quotes with ", which both shells read.
#include <array>
#include <cstdio>
#include <cstdlib>
#include <string>
#include <utility>

#ifdef _WIN32
#include <process.h>
#else
#include <sys/wait.h>
#include <unistd.h>
#endif

struct Shell {
#ifdef _WIN32
  static constexpr const char* kNowhere = "NUL";
  /// cmd takes the first and the last quote of a line away: a pair around it leaves its own.
  static std::string line(const std::string& command) { return "\"" + command + "\""; }
  static FILE* open(const std::string& command) { return _popen(line(command).c_str(), "rb"); }
  static int close(FILE* pipe) { return _pclose(pipe); }
  static void set(const char* name, const std::string& value) { _putenv_s(name, value.c_str()); }
  static int process() { return _getpid(); }
#else
  static constexpr const char* kNowhere = "/dev/null";
  static std::string line(const std::string& command) { return command; }
  static FILE* open(const std::string& command) { return popen(command.c_str(), "r"); }
  /// The command's exit code, -1 when it did not exit.
  static int close(FILE* pipe) {
    const int status = pclose(pipe);
    return WIFEXITED(status) ? WEXITSTATUS(status) : -1;
  }
  /// A variable of the environment of the commands run from here on.
  static void set(const char* name, const std::string& value) { setenv(name, value.c_str(), 1); }
  static int process() { return static_cast<int>(getpid()); }
#endif

  /// What a command writes on its standard output, and its exit code; -1 when it cannot be run.
  static std::pair<std::string, int> run(const std::string& command) {
    std::string out;
    FILE* pipe = open(command);
    if (!pipe) return {out, -1};
    std::array<char, 4096> buffer{};
    std::size_t n = 0;
    while ((n = std::fread(buffer.data(), 1, buffer.size(), pipe)) > 0) out.append(buffer.data(), n);
    return {out, close(pipe)};
  }
};
