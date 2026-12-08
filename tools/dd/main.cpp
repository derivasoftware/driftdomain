// dd: the metadomain on driftcore (DS-598). `dd read FILE.dd|DIR ...` writes the dd-ir/0 domain document of the files
// named, as the PoC's reader writes it.
#include <iostream>
#include <string>
#include <vector>

#include "drift/dd/ReadError.hpp"
#include "drift/dd/Reader.hpp"

int main(int argc, char** argv) {
  const std::string usage = "usage: dd read FILE.dd|DIR [FILE.dd|DIR ...]\n";
  if (argc < 3 || std::string(argv[1]) != "read") {
    std::cerr << usage;
    return 2;
  }
  try {
    const std::vector<std::string> named(argv + 2, argv + argc);
    std::cout << drift::dd::Reader::written(drift::dd::Reader::document(drift::dd::Reader::files(named)));
  } catch (const drift::dd::ReadError& error) {
    std::cerr << error.what() << "\n";
    return 1;
  }
  return 0;
}
