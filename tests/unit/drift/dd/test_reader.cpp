#include <gtest/gtest.h>

#include <filesystem>
#include <fstream>

#include "drift/dd/ReadError.hpp"
#include "drift/dd/Reader.hpp"
#include "support/Scratch.hpp"

using drift::dd::Json;
using drift::dd::Reader;

/// A folder stands for every .dd file under it, sorted by path; a file named is taken as it is, in the order named.
TEST(TestReader, TakesAFolderAsItsDdFilesSorted) {
  const std::filesystem::path root = support::Scratch::own() / "dd_reader_files";
  std::filesystem::remove_all(root);
  std::filesystem::create_directories(root / "b");
  for (const char* name : {"b/z.dd", "a.dd", "notes.txt"}) support::Scratch::writeAt(root / name, "");
  const std::vector<std::string> got = Reader::files({(root / "x.dd").generic_string(), root.generic_string()});
  EXPECT_EQ(got, (std::vector<std::string>{(root / "x.dd").generic_string(), (root / "a.dd").generic_string(),
                                           (root / "b/z.dd").generic_string()}));
  std::filesystem::remove_all(root);
}

/// The document is written as the PoC writes it: indented by two, UTF-8 as is, a newline at the end.
TEST(TestReader, WritesTheDocumentAsThePocDoes) {
  const Json document = Json::object({{"ir", "dd-ir/0"}, {"traits", Json::array()}, {"name", "señal"}});
  EXPECT_EQ(Reader::written(document), "{\n  \"ir\": \"dd-ir/0\",\n  \"traits\": [],\n  \"name\": \"señal\"\n}\n");
}

/// Files given as text are read as the same files on disk are, and none is touched (DS-1044).
TEST(TestReader, ReadsADocumentFromFilesGivenAsText) {
  const Json document = Reader::documentOf({{"m.dd", "domain d {\n  module m {\n    entity box : static {}\n  }\n}\n"}});
  ASSERT_TRUE(document.contains("domains"));
  EXPECT_EQ(document["domains"][0]["name"], "d");
  EXPECT_THROW(Reader::documentOf({{"bad.dd", "domain d {"}}), drift::dd::ReadError);
}
