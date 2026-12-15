// dd's bases are the core's (DS-1203): a domain read from its .dd files names them as parents, the document carries
// them as driftcore's kind table holds them, and each kind loaded descends from the one its parents lead to.
#include <gtest/gtest.h>

#include <filesystem>
#include <fstream>
#include <string>

#include "drift/core/kind/KindTable.hpp"
#include "drift/dd/IrLoader.hpp"
#include "drift/dd/Model.hpp"
#include "drift/dd/Reader.hpp"

namespace {

using drift::dd::IrLoader;
using drift::dd::Json;
using drift::dd::Model;
using drift::dd::Reader;

/// The names a table of the core's holds, in its order.
Json names(const drift::core::kind::KindTable& table) {
  Json out = Json::array();
  for (drift::core::kind::KindId k = 0; k < table.size(); ++k) out.push_back(table.nameOf(k));
  return out;
}

TEST(TestCoreBases, ADomainReadFromItsDdFilesDescendsFromTheCoresBasesAndItsDocumentCarriesThem) {
  const std::filesystem::path file = std::filesystem::temp_directory_path() / "dd_core_bases.dd";
  std::ofstream(file, std::ios::binary) << "domain d {\n"
                                           "  entity thing : static {\n  }\n"
                                           "  entity step : dynamic {\n  }\n"
                                           "  entity rule : logic {\n  }\n"
                                           "  entity board : view {\n  }\n"
                                           "  entity issue : finding {\n  }\n"
                                           "  entity part : thing {\n  }\n"
                                           "  entity plain {\n  }\n"
                                           "}\n";
  const Json document = Reader::document({file.generic_string()});

  // the document carries the core's bases, as its kind tables hold them, so the generator reads them from it
  EXPECT_EQ(document["bases"]["entities"], names(drift::core::kind::KindTable::entities()));
  EXPECT_EQ(document["bases"]["relations"], names(drift::core::kind::KindTable::relations()));

  Model model;
  IrLoader(model).load(document);
  const auto baseOf = [&model](const std::string& kind) { return model.kind(model.kindId("d:" + kind)).base; };
  EXPECT_EQ(baseOf("thing"), "static");
  EXPECT_EQ(baseOf("step"), "dynamic");
  EXPECT_EQ(baseOf("rule"), "logic");
  EXPECT_EQ(baseOf("board"), "view");
  EXPECT_EQ(baseOf("issue"), "finding");
  EXPECT_EQ(baseOf("part"), "static");   // through its parent
  EXPECT_EQ(baseOf("plain"), "static");  // written with no parent: static, as the reader has it
}

}  // namespace
