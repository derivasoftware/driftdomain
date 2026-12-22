// Runs the unit tests of drift::dd::python in the Python they are a module of, with gtest's own arguments (units.cpp).
#include <cstdio>
#include <string>
#include <vector>

#include "support/Shell.hpp"

#ifdef _WIN32
int main(int argc, char** argv) {  // a process there is not replaced by another: the shell runs Python and this one waits
  std::string command = "\"" DD_PYTHON "\" -c \"import sys; sys.path.insert(0, '" DD_UNITS "'); import python_units; sys.exit(python_units.main(sys.argv))\"";
  for (int i = 1; i < argc; ++i) command += std::string(" \"") + argv[i] + "\"";
  return std::system(Shell::line(command).c_str());
}
#else
int main(int argc, char** argv) {
  static char python[] = DD_PYTHON, option[] = "-c";
  static char program[] = "import sys; sys.path.insert(0, '" DD_UNITS "'); import python_units; sys.exit(python_units.main(sys.argv))";
  std::vector<char*> arguments{python, option, program};
  arguments.insert(arguments.end(), argv + 1, argv + argc);
  arguments.push_back(nullptr);
  execv(python, arguments.data());
  std::perror(python);
  return 127;
}
#endif
