#pragma once
// A finding's message as two systems' C++ libraries let it be compared (DS-1370): why a pattern does not compile is told in
// the library's own words, and Microsoft's are not those the expected findings were written with (REQ-01771-1).
#include <string>

struct Message {
  /// The message whole, but on Windows without why a pattern does not compile.
  static std::string comparable(std::string message) {
#ifdef _MSC_VER
    static const std::string kWhy = "which does not compile: ";
    if (const auto at = message.find(kWhy); at != std::string::npos) message.resize(at + kWhy.size());
#endif
    return message;
  }
};
