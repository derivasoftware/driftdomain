#include <gtest/gtest.h>

#include <map>
#include <set>
#include <string>
#include <vector>

#include "drift/dd/store/Skip.hpp"
#include "drift/dd/store/Values.hpp"

using drift::dd::store::Skip;
using drift::dd::store::Values;

TEST(TestValues, ABaseIsTheTextBeforeANumberedTail) {
  EXPECT_EQ(Values::baseOf("REQ-00001-2"), "REQ-00001");
  EXPECT_EQ(Values::baseOf("name-x"), "name-x");
  EXPECT_EQ(Values::baseOf("trailing-"), "trailing-");
}

TEST(TestValues, ARevisionIsTheNumberedTailAndAbsentWithoutOne) {
  EXPECT_EQ(Values::revisionOf("REQ-00001-12"), 12);
  EXPECT_THROW(Values::revisionOf("plain"), Skip);
}

TEST(TestValues, TwoCollectionsIntersectWhenTheyShareAMember) {
  EXPECT_TRUE(Values::intersects(std::vector<int>{1, 2}, std::vector<int>{2, 3}));
  EXPECT_FALSE(Values::intersects(std::vector<int>{1}, std::vector<int>{3}));
  EXPECT_TRUE(Values::intersects(std::vector<std::string>{"a"}, std::set<std::string>{"a"}));
  EXPECT_TRUE(Values::intersects(std::vector<std::int64_t>{2}, std::vector<double>{2.0}));  // by their JSON
}

TEST(TestValues, ChangedKeysAreTheKeysThatDifferSortedAndNotExcepted) {
  const std::map<std::string, std::string> a{{"x", "1"}, {"y", "2"}, {"z", "3"}};
  const std::map<std::string, std::string> b{{"x", "1"}, {"y", "9"}, {"w", "0"}};
  EXPECT_EQ(Values::changedKeys(a, b, {"z"}), (std::vector<std::string>{"w", "y"}));
}

TEST(TestValues, AMessageFillsEachKeyAndJoinsAList) {
  EXPECT_EQ(Values::joined({"a", "b"}), "a, b");
  EXPECT_EQ(Values::fill("{a} and {b} {", [](const std::string& k) { return "<" + k + ">"; }), "<a> and <b> {");
}

TEST(TestValues, AStemDropsATrailingVersionAndKeepsOneCharacter) {
  EXPECT_EQ(Values::stem("python3"), "python");
  EXPECT_EQ(Values::stem("cpp17"), "cpp");
  EXPECT_EQ(Values::stem("go"), "go");
  EXPECT_EQ(Values::stem("9"), "9");
}

TEST(TestValues, TwoNamesAreOneEditApartByOneInsertionDeletionSubstitutionOrSwap) {
  EXPECT_TRUE(Values::oneEditApart("cobl", "cobol"));     // an insertion
  EXPECT_TRUE(Values::oneEditApart("pythonn", "python"));  // a deletion
  EXPECT_TRUE(Values::oneEditApart("kobol", "cobol"));    // a substitution
  EXPECT_TRUE(Values::oneEditApart("pyhton", "python"));  // two neighbours swapped
  EXPECT_FALSE(Values::oneEditApart("cobol", "cobol"));   // the same name is no misspelling
  EXPECT_FALSE(Values::oneEditApart("rust", "ruby"));     // two edits
  EXPECT_FALSE(Values::oneEditApart("c", "cpp"));         // two insertions
}

TEST(TestValues, AJoinPutsTheSeparatorBetweenEachTwoMembersEvenEmptyOnes) {
  EXPECT_EQ(Values::join({"a", "b", "c"}, " | "), "a | b | c");
  EXPECT_EQ(Values::join({"", "b"}, ","), ",b");
  EXPECT_EQ(Values::join({}, ","), "");
}

TEST(TestValues, TwoListsAreTheSameWhenTheyHoldTheSameValuesInAnyOrderEachOnce) {
  using drift::dd::store::Values;
  EXPECT_TRUE(Values::same(std::vector<std::string>{"b", "a", "a"}, std::vector<std::string>{"a", "b"}));
  EXPECT_FALSE(Values::same(std::vector<std::string>{"a"}, std::vector<std::string>{"a", "c"}));
  EXPECT_TRUE(Values::same(std::vector<std::string>{}, std::vector<std::string>{}));
}

TEST(TestValues, ASplitTrimsEachPartAndDropsTheEmptyOnes) {
  EXPECT_EQ(Values::split(" cpp, python ,,  ", ","), (std::vector<std::string>{"cpp", "python"}));
  EXPECT_EQ(Values::split("go", ","), (std::vector<std::string>{"go"}));
  EXPECT_TRUE(Values::split(" ", ",").empty());
}

TEST(TestValues, ASplitOutsideQuotesDoesNotCutBetweenDoubleQuotes) {
  EXPECT_EQ(Values::splitOutsideQuotes(R"(holds x == "a;b"; never y)", ";"),
            (std::vector<std::string>{R"(holds x == "a;b")", "never y"}));
  EXPECT_EQ(Values::splitOutsideQuotes(R"("a;b";"c;d")", ";"), (std::vector<std::string>{R"("a;b")", R"("c;d")"}));
}

TEST(TestValues, AQuoteLeftOpenRunsToTheEndAndNothingAfterItIsCut) {
  EXPECT_EQ(Values::splitOutsideQuotes(R"(a; "b; c; d)", ";"), (std::vector<std::string>{"a", R"("b; c; d)"}));
}

TEST(TestValues, ABackslashEscapesNoQuoteAsInDsStrings) {
  // "a\" closes at its second quote, so the ; after it cuts
  EXPECT_EQ(Values::splitOutsideQuotes(R"("a\"; b)", ";"), (std::vector<std::string>{R"("a\")", "b"}));
}

TEST(TestValues, ASplitOutsideQuotesTrimsAndDropsTheEmptyPartsAsASplitDoes) {
  EXPECT_EQ(Values::splitOutsideQuotes(" cpp; python ;;  ", ";"), (std::vector<std::string>{"cpp", "python"}));
  EXPECT_EQ(Values::splitOutsideQuotes(";;", ";"), std::vector<std::string>{});
  EXPECT_EQ(Values::splitOutsideQuotes("", ";"), std::vector<std::string>{});
  EXPECT_EQ(Values::splitOutsideQuotes("go", ""), (std::vector<std::string>{"go"}));
  EXPECT_EQ(Values::splitOutsideQuotes("a;b", ";"), Values::split("a;b", ";"));
}

TEST(TestValues, UniqueKeepsEachMemberOnceSorted) {
  EXPECT_EQ(Values::unique(std::vector<std::string>{"python", "cpp", "python"}), (std::vector<std::string>{"cpp", "python"}));
}

TEST(TestValues, TheFirstAndTheRestOfAListAndAnEmptyOneReadsAsAbsent) {
  const std::vector<std::string> xs{"a", "b", "c"};
  EXPECT_EQ(Values::first(xs), "a");
  EXPECT_EQ(Values::rest(xs), (std::vector<std::string>{"b", "c"}));
  EXPECT_THROW(Values::first(std::vector<std::string>{}), drift::dd::store::Skip);
  EXPECT_THROW(Values::rest(std::vector<std::string>{}), drift::dd::store::Skip);
}

TEST(TestValues, AMessageWritesABraceForEachDoubledOneAndReadsNoKeyInIt) {
  const auto key = [](const std::string& k) { return "<" + k + ">"; };
  EXPECT_EQ(Values::fill("write {{ ... }} with {n}", key), "write { ... } with <n>");
  EXPECT_EQ(Values::fill("{{a}}", key), "{a}");
  EXPECT_EQ(Values::plain("a }} b } c"), "a } b } c");
}

TEST(TestValues, AValueIsAmongAListWhenOneOfItsMembersEqualsIt) {
  EXPECT_TRUE(Values::among(std::vector<std::string>{"a", "b"}, std::string("b")));
  EXPECT_FALSE(Values::among(std::vector<std::int64_t>{1, 2}, std::int64_t{3}));
}

TEST(TestValues, ARecordsFieldIsReadAsWrittenAndAMissingOrNullOneIsAbsent) {
  const drift::dd::store::Ojson r = drift::dd::store::Ojson::parse(R"({"to": "Open", "n": 2, "none": null, "l": [{"left": "a"}]})");
  EXPECT_EQ(Values::field(r, "to"), "Open");
  EXPECT_THROW(Values::field(r, "from"), drift::dd::store::Skip);
  EXPECT_THROW(Values::field(r, "none"), drift::dd::store::Skip);
  EXPECT_THROW(Values::field(drift::dd::store::Ojson("text"), "to"), drift::dd::store::Skip);
  EXPECT_EQ(Values::items(Values::field(r, "l")).size(), 1u);
  EXPECT_TRUE(Values::items(Values::field(r, "to")).empty());
  EXPECT_THROW(Values::items(drift::dd::store::Ojson::parse("[1, null]")), drift::dd::store::Skip);
}

TEST(TestValues, ARecordsValueIsWrittenAndComparedAsTheEngineReadsALiteral) {
  using drift::dd::store::Ojson;
  EXPECT_EQ(Values::textOf(Ojson::parse(R"(["a", 2, true])")), "a, 2, true");
  EXPECT_EQ(Values::textOf(Ojson::parse(R"({"k": "v"})")), R"({"k":"v"})");  // compact, as the engine dumps it
  EXPECT_TRUE(Values::compare("==", Ojson("ghost"), Ojson(std::string("ghost"))));
  EXPECT_TRUE(Values::compare("<", Ojson(1), Ojson(2.5)));
  EXPECT_FALSE(Values::compare("==", Ojson("1"), Ojson(1)));  // in no order
  EXPECT_TRUE(Values::compare(">", Ojson("1"), Ojson(1)));    // in no order reads as greater, as the engine
  EXPECT_TRUE(Values::amongJson(std::vector<std::string>{"Open", "Closed"}, Ojson("Closed")));
  EXPECT_FALSE(Values::amongJson(std::vector<std::string>{"Open"}, Ojson(1)));
}

TEST(TestValues, ReachableFollowsTheRecordsEdgesFromTheStartSortedEachOnce) {
  using drift::dd::store::Ojson;
  const std::vector<Ojson> edges{Ojson::parse(R"({"from": "a", "to": "c"})"), Ojson::parse(R"({"from": "c", "to": "b"})"),
                                 Ojson::parse(R"({"from": "b", "to": "a"})"), Ojson::parse(R"({"from": "x", "to": 1})")};
  EXPECT_EQ(Values::reachable("a", edges, "from", "to"), (std::vector<std::string>{"a", "b", "c"}));
  EXPECT_TRUE(Values::reachable("x", edges, "from", "to").empty());
}

TEST(TestValues, UnqualifiedDropsEachQualifierAndEverySpaceAsDsComparesTwoSignatures) {
  // ds's InterfaceContracts: WrittenType::unqualified, then the spaces gone (DS-958)
  EXPECT_EQ(Values::unqualified("std::map<std::string, int>"), "map<string,int>");
  EXPECT_EQ(Values::unqualified("pi::animals::Animal"), "Animal");
  EXPECT_EQ(Values::unqualified("const ::ns::T &"), "const::T&");  // a "::" no name stands before is kept
  EXPECT_EQ(Values::unqualified("std ::string"), "std::string");   // a space before "::": no qualifier, as ds reads it
  EXPECT_EQ(Values::unqualified("v2::x"), "x");
  EXPECT_EQ(Values::unqualified("2x::y"), "2x::y");  // a word that starts with a digit is no name
  EXPECT_EQ(Values::unqualified(""), "");
}

TEST(TestValues, UnqualifiedKeepsATemplatesOuterTypeSoVectorAndSetStayTwo) {
  // the use-case check's Identity::lastName reads both as "string>" and misses the difference (DS-1105); this does not
  EXPECT_NE(Values::unqualified("std::vector<std::string>"), Values::unqualified("std::set<std::string>"));
  EXPECT_EQ(Values::unqualified(std::vector<std::string>{"std::vector<std::string>", "int"}),
            (std::vector<std::string>{"vector<string>", "int"}));
}

TEST(TestValues, EachGivesOneKeyOfEveryRecordAndAnEmptyTextWhereNoneIsWritten) {
  using drift::dd::store::Ojson;
  const Ojson params = Ojson::parse(R"([{"name": "a", "type": "int"}, {"name": "b"}, {"name": "c", "type": null}, 3])");
  EXPECT_EQ(Values::each(params.get<std::vector<Ojson>>(), "type"), (std::vector<std::string>{"int", "", "", ""}));
  EXPECT_TRUE(Values::each(std::vector<Ojson>{}, "type").empty());
}
