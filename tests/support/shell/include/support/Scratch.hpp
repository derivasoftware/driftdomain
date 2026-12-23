// The files a test writes: in a folder this run makes for itself, so what another run or another user left in a shared
// temporary folder is never read in their place, and a file that cannot be written fails the test (DS-1383).
#pragma once

#include <chrono>
#include <filesystem>
#include <fstream>
#include <stdexcept>
#include <string>

#include "support/Shell.hpp"

namespace support {

class Scratch {
 public:
  /// This run's folder, made the first time and removed at the end.
  static const Scratch& own() {
    static const Scratch made;
    return made;
  }
  Scratch() {
    const std::string stem = "dd-test-" + std::to_string(Shell::process()) + "-" +
                             std::to_string(std::chrono::steady_clock::now().time_since_epoch().count()) + "-";
    // create_directory says false of one that is there: the folder is always new
    for (int n = 0; root_.empty(); ++n) {
      const std::filesystem::path tried = std::filesystem::temp_directory_path() / (stem + std::to_string(n));
      if (std::filesystem::create_directory(tried)) root_ = tried;
    }
  }
  ~Scratch() {
    std::error_code ignored;
    std::filesystem::remove_all(root_, ignored);
  }
  Scratch(const Scratch&) = delete;
  Scratch& operator=(const Scratch&) = delete;

  std::filesystem::path operator/(const std::string& name) const { return root_ / name; }

  /// A file of this folder with that text, its folders made; throws when it is not written whole.
  std::filesystem::path write(const std::string& name, const std::string& text) const { return writeAt(root_ / name, text); }
  static std::filesystem::path writeAt(const std::filesystem::path& file, const std::string& text) {
    std::filesystem::create_directories(file.parent_path());
    std::ofstream out(file, std::ios::binary);
    out << text;
    out.close();
    if (!out) throw std::runtime_error("cannot write " + file.string());
    return file;
  }

 private:
  std::filesystem::path root_;
};

}  // namespace support
