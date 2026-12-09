// The instance reader's own rules (DS-963), over .dd files written here: values, lists and links, a qualified kind kept,
// the files of a folder by folder then by name, hidden ones and other files left out.
#include <gtest/gtest.h>

#include <filesystem>
#include <fstream>
#include <string>

#include "drift/dd/InstanceReader.hpp"
#include "drift/dd/ReadError.hpp"

namespace fs = std::filesystem;

class TestInstanceReader : public ::testing::Test {
 protected:
  void SetUp() override {
    root_ = fs::temp_directory_path() / ("dd-instances-" + std::to_string(::testing::UnitTest::GetInstance()->random_seed()) + "-" +
                                         ::testing::UnitTest::GetInstance()->current_test_info()->name());
    fs::remove_all(root_);
    fs::create_directories(root_ / "a");
  }
  void TearDown() override { fs::remove_all(root_); }
  void write(const std::string& relative, const std::string& text) const { std::ofstream(root_ / relative) << text; }
  fs::path root_;
};

TEST_F(TestInstanceReader, ReadsFieldsLinksAndAQualifiedKind) {
  write("x.dd", "item IT-1 {\n  size: 3\n  ratio: 0.5\n  done: true\n  tags: [\"a\", \"b\"]\n  size: 4\n  @uses IT-2 IT-3\n  @uses IT-4\n}\n"
                "other:thing T-1 {\n}\n");
  const drift::dd::Json read = drift::dd::InstanceReader::document(root_.string(), "d");
  ASSERT_EQ(read["instances"].size(), 2u);
  const drift::dd::Json& one = read["instances"][0];
  EXPECT_EQ(one["kind"], "d:item");
  EXPECT_EQ(one["attributes"].dump(), R"({"size":4,"ratio":0.5,"done":true,"tags":["a","b"]})");  // a key again: last value, first place
  EXPECT_EQ(one["refs"].dump(), R"({"uses":["IT-2","IT-3","IT-4"]})");
  EXPECT_EQ(one["location"].dump(), R"({"file":"x.dd","line":1})");
  EXPECT_EQ(read["instances"][1]["kind"], "other:thing");
  EXPECT_EQ(read["workspace"], root_.filename().string());
}

TEST_F(TestInstanceReader, WalksEveryFolderByFolderThenByNameLeavingOutHiddenAndOtherFiles) {
  write("b.dd", "item B {\n}\n");
  write("a/z.dd", "item AZ {\n}\n");
  write("a.dd", "item A {\n}\n");
  write(".hidden.dd", "item H {\n}\n");
  fs::create_directories(root_ / ".kept");
  write(".kept/k.dd", "item K {\n}\n");  // a hidden folder is walked, as the PoC walks it: only a hidden file is left out
  write("notes.txt", "not dd");
  const drift::dd::Json read = drift::dd::InstanceReader::document(root_.string(), "d");
  std::string names;
  for (const auto& i : read["instances"]) names += i["name"].get<std::string>() + "@" + i["location"]["file"].get<std::string>() + " ";
  EXPECT_EQ(names, "A@a.dd B@b.dd K@.kept/k.dd AZ@a/z.dd ");  // the folder's own files, then its folders'
}

TEST_F(TestInstanceReader, RefusesAFileThatDoesNotParse) {
  write("x.dd", "item IT-1 {\n  size: \n");
  EXPECT_THROW(drift::dd::InstanceReader::document(root_.string(), "d"), drift::dd::ReadError);
}
