// The C layer of a generated domain, over each instance document of the domain's cases (DS-1363): what it finds is what
// the engine finds, byte for byte, when it loads the document, when every value and ref of it is written again as it
// was, when the same instances are made one by one, and when some are deleted, and
// so is what a copy finds, a store restored from its image and one given the document as values (DS-1373); and the refs it navigates while the
// store is edited are those a store loaded with the same data has. Built with test_generated_goldens.cpp, whose cases
// these are.
#include <gtest/gtest.h>

#include <algorithm>
#include <deque>
#include <filesystem>
#include <fstream>
#include <memory>
#include <set>
#include <sstream>
#include <string>
#include <utility>
#include <vector>

#include "dd_store.hpp"
#include "domain.h"

namespace fs = std::filesystem;
using Json = nlohmann::ordered_json;
using Key = dd_generated::Store;

class TestCLayerGoldens : public ::testing::TestWithParam<std::string> {
 public:
  using Store = std::unique_ptr<domain_store, void (*)(domain_store*)>;

  static std::vector<std::string> cases() {
    std::vector<std::string> out;
    const std::string suffix = ".instances.json";
    for (const auto& entry : fs::directory_iterator(DD_GENERATED_FIXTURES)) {
      const std::string file = entry.path().filename().string();
      if (file.size() <= suffix.size() || file.compare(file.size() - suffix.size(), suffix.size(), suffix) != 0) continue;
      const std::string name = file.substr(0, file.size() - suffix.size());
      const bool own = fs::exists(fs::path(DD_GENERATED_FIXTURES) / (name + ".ir.json"));
      const std::string ir = DD_GENERATED_IR;
      if (own ? name == ir : (ir == "parcels" || ir == "*")) out.push_back(name);
    }
    std::sort(out.begin(), out.end());
    return out;
  }

  static std::string text(const fs::path& path) {
    std::ifstream in(path, std::ios::binary);
    std::ostringstream out;
    out << in.rdbuf();
    return out.str();
  }
  static std::string text(const domain_text& t) { return std::string(t.data, t.size); }

  std::string document() const { return text(fs::path(DD_GENERATED_FIXTURES) / (GetParam() + ".instances.json")); }
  std::string golden() const {
#ifdef DD_GENERATED_GOLDEN
    return text(fs::path(DD_GENERATED_FIXTURES) / DD_GENERATED_GOLDEN);
#else
    return text(fs::path(DD_GENERATED_FIXTURES) / (GetParam() + ".findings.json"));
#endif
  }

  static Store open() { return Store(domain_open(), &domain_close); }
  static Store loaded(const std::string& json) {
    Store s = open();
    EXPECT_EQ(domain_load(s.get(), json.data(), json.size()), DOMAIN_OK) << domain_error(s.get());
    return s;
  }
  static std::string checked(domain_store* s) {
    std::size_t count = 0;
    EXPECT_EQ(domain_check(s, &count), DOMAIN_OK) << domain_error(s);
    domain_text json{};
    EXPECT_EQ(domain_findings_json(s, &json), DOMAIN_OK) << domain_error(s);
    return text(json);
  }
  /// What the instance writes under a key, where the document holds it; nothing when it writes none.
  static const Json& part(const Json& in, const char* key) {
    static const Json kNone = Json::object();
    return in.contains(key) ? in.at(key) : kNone;
  }
  static int number(const std::string& name) { return Key::key(name) + 1; }

  static std::vector<domain_entity> entities(domain_store* s) {
    std::vector<domain_entity> out;
    domain_entity e = 0;
    while (domain_next(s, 0, e, &e) == DOMAIN_OK && e != 0) out.push_back(e);
    return out;
  }
  static std::vector<domain_entity> targets(domain_store* s, domain_entity e, const std::string& ref) {
    std::size_t count = 0;
    if (domain_targets(s, e, number(ref), nullptr, 0, &count) != DOMAIN_OK) return {};
    std::vector<domain_entity> out(count);
    EXPECT_EQ(domain_targets(s, e, number(ref), out.data(), out.size(), &count), DOMAIN_OK);
    return out;
  }
  static std::string saved(domain_store* s) {
    domain_text image{};
    EXPECT_EQ(domain_save(s, &image), DOMAIN_OK) << domain_error(s);
    return text(image);
  }
  /// A JSON as the layer's value, its members in `room` and its texts the JSON's own.
  static domain_value valueOf(const Json& json, std::deque<std::vector<domain_value>>& room) {
    domain_value out{};
    const auto textual = [](const std::string& text) {
      domain_value v{};
      v.type = DOMAIN_VALUE_TEXT;
      v.size = text.size();
      v.as.text = text.data();
      return v;
    };
    if (json.is_string()) return textual(json.get_ref<const std::string&>());
    if (json.is_boolean()) out.type = DOMAIN_VALUE_BOOL, out.as.truth = json.get<bool>();
    else if (json.is_number_unsigned()) out.type = DOMAIN_VALUE_NATURAL, out.as.natural = json.get<std::uint64_t>();
    else if (json.is_number_integer()) out.type = DOMAIN_VALUE_INT, out.as.whole = json.get<std::int64_t>();
    else if (json.is_number()) out.type = DOMAIN_VALUE_FLOAT, out.as.real = json.get<double>();
    else if (json.is_structured()) {
      std::vector<domain_value> members;
      if (json.is_array())
        for (const Json& one : json) members.push_back(valueOf(one, room));
      else
        for (const auto& [key, one] : json.get_ref<const Json::object_t&>()) members.push_back(textual(key)), members.push_back(valueOf(one, room));
      out.type = json.is_array() ? DOMAIN_VALUE_LIST : DOMAIN_VALUE_MAP;
      out.size = json.size();
      out.as.items = room.emplace_back(std::move(members)).data();
    }
    return out;
  }
  static Json jsonOf(const domain_value& v) {
    switch (v.type) {
      case DOMAIN_VALUE_BOOL: return v.as.truth != 0;
      case DOMAIN_VALUE_INT: return v.as.whole;
      case DOMAIN_VALUE_NATURAL: return v.as.natural;
      case DOMAIN_VALUE_FLOAT: return v.as.real;
      case DOMAIN_VALUE_TEXT: return std::string(v.as.text, v.size);
      case DOMAIN_VALUE_LIST: {
        Json out = Json::array();
        for (std::size_t i = 0; i < v.size; ++i) out.push_back(jsonOf(v.as.items[i]));
        return out;
      }
      case DOMAIN_VALUE_MAP: {
        Json out = Json::object();
        for (std::size_t i = 0; i < v.size; ++i) out[jsonOf(v.as.items[2 * i]).get<std::string>()] = jsonOf(v.as.items[2 * i + 1]);
        return out;
      }
      default: return nullptr;
    }
  }
  /// Every ref of every entity both ways, each entity named by its place among those that stand.
  static std::string refs(domain_store* s) {
    const auto all = entities(s);
    std::string out;
    const auto place = [&](domain_entity e) { return std::to_string(std::find(all.begin(), all.end(), e) - all.begin()) + " "; };
    for (const domain_entity e : all) {
      for (int ref = 1; !Key::key_name(ref - 1).empty(); ++ref) {
        const auto to = targets(s, e, std::string(Key::key_name(ref - 1)));
        if (to.empty()) continue;
        out += place(e) + std::string(Key::key_name(ref - 1)) + ": ";
        for (const domain_entity t : to) out += place(t);
        out += "\n";
      }
      for (int inverse = 1; !Key::inverse_name(inverse - 1).empty(); ++inverse) {
        std::vector<domain_entity> from(all.size());
        std::size_t count = 0;
        if (domain_sources(s, e, inverse, from.data(), from.size(), &count) != DOMAIN_OK || count == 0) continue;
        out += place(e) + std::string(Key::inverse_name(inverse - 1)) + "<- ";
        for (std::size_t i = 0; i < count; ++i) out += place(from[i]);
        out += "\n";
      }
    }
    return out;
  }
  /// An entity of every kind that has any, made and deleted.
  static void comeAndGo(domain_store* s) {
    for (int kind = 1; kind <= static_cast<int>(Key::kinds().size()); ++kind) {
      domain_entity e = 0;
      if (domain_create(s, kind, "come-and-gone", 13, &e) == DOMAIN_E_ABSTRACT) continue;
      ASSERT_NE(e, 0u) << domain_error(s);
      ASSERT_EQ(domain_delete(s, e), DOMAIN_OK) << domain_error(s);
    }
  }
  /// The document's instances made one by one, each with its values and refs before the next: a name is written before what
  /// it names is made. `kept` is the document of what the layer took: no value or ref it refuses, no place, no history.
  static Store built(const Json& document, Json& kept) {
    Store s = open();
    kept = Json{{"ir", "dd-ir/0"}, {"instances", Json::array()}};
    for (const Json& in : document.at("instances")) {
      const std::string kind = in.at("kind"), name = in.at("name");
      domain_entity e = 0;
      if (Key::kind_id(kind) < 0 || domain_create(s.get(), Key::kind_id(kind) + 1, name.data(), name.size(), &e) != DOMAIN_OK) continue;
      Json made{{"kind", kind}, {"name", name}, {"attributes", Json::object()}, {"refs", Json::object()}};
      for (const auto& a : part(in, "attributes").items()) {
        const std::string value = a.value().dump();
        if (number(a.key()) > 0 && domain_set_json(s.get(), e, number(a.key()), value.data(), value.size()) == DOMAIN_OK)
          made["attributes"][a.key()] = a.value();
      }
      for (const auto& r : part(in, "refs").items())
        for (const Json& t : r.value()) {
          const std::string to = t;
          if (number(r.key()) > 0 && domain_add_name(s.get(), e, number(r.key()), to.data(), to.size()) == DOMAIN_OK &&
              std::find(made["refs"][r.key()].begin(), made["refs"][r.key()].end(), t) == made["refs"][r.key()].end())
            made["refs"][r.key()].push_back(t);
        }
      kept["instances"].push_back(std::move(made));
    }
    for (Json& in : kept["instances"])  // a ref the layer refused every name of
      for (auto r = in["refs"].begin(); r != in["refs"].end();) r = r.value().is_null() ? in["refs"].erase(r) : std::next(r);
    return s;
  }
};

TEST_P(TestCLayerGoldens, ALoadedDocumentFindsWhatTheEngineFindsEachTimeItIsChecked) {
  const Store s = loaded(document());
  EXPECT_EQ(checked(s.get()), golden());
  EXPECT_EQ(checked(s.get()), golden());
}

TEST_P(TestCLayerGoldens, ADocumentWrittenAgainAsItWasFindsTheSame) {
  const Json json = Json::parse(document());
  const Store s = loaded(document());
  std::set<std::pair<std::string, std::string>> seen;
  bool reopened = false;
  for (const Json& in : json.at("instances")) reopened = !seen.emplace(in.at("kind"), in.at("name")).second || reopened;
  comeAndGo(s.get());
  if (!reopened) {
    const auto all = entities(s.get());
    ASSERT_EQ(all.size(), json.at("instances").size());
    for (std::size_t i = 0; i < all.size(); ++i) {
      const Json& in = json.at("instances")[i];
      if (Key::kind_id(in.at("kind")) < 0 || in.contains("clauses")) continue;  // a clause's place is where it was written
      for (const auto& a : part(in, "attributes").items()) {
        domain_text value{};
        const int status = number(a.key()) > 0 ? domain_get_json(s.get(), all[i], number(a.key()), &value) : DOMAIN_E_ABSENT;
        if (status != DOMAIN_OK) continue;  // no value the store took
        const std::string was = text(value);
        ASSERT_EQ(domain_set_json(s.get(), all[i], number(a.key()), was.data(), was.size()), DOMAIN_OK) << domain_error(s.get());
      }
      if (in.contains("ref_locations")) continue;  // so is a ref's
      for (const auto& r : part(in, "refs").items()) {
        if (number(r.key()) == 0 || domain_clear(s.get(), all[i], number(r.key())) != DOMAIN_OK) continue;
        ASSERT_TRUE(targets(s.get(), all[i], r.key()).empty());
        for (const Json& t : r.value()) {
          const std::string to = t;
          const int status = domain_add_name(s.get(), all[i], number(r.key()), to.data(), to.size());
          if (status == DOMAIN_E_TYPE) return;  // the engine tells this name (E-REF-KIND); the layer refuses to write it
          ASSERT_EQ(status, DOMAIN_OK) << domain_error(s.get());
        }
      }
    }
  }
  const std::string edited = refs(s.get());
  EXPECT_EQ(checked(s.get()), golden());
  EXPECT_EQ(edited, refs(s.get()));  // as the check resolved every name again
}

TEST_P(TestCLayerGoldens, InstancesMadeOneByOneFindWhatTheirDocumentFinds) {
  Json kept;
  const Store s = built(Json::parse(document()), kept);
  const Store whole = loaded(kept.dump());
  EXPECT_EQ(refs(s.get()), refs(whole.get()));
  EXPECT_EQ(checked(s.get()), checked(whole.get()));
}

TEST_P(TestCLayerGoldens, DeletedInstancesLeaveWhatTheDocumentWithoutThemFinds) {
  Json kept;
  const Store s = built(Json::parse(document()), kept);
  Json left{{"ir", "dd-ir/0"}, {"instances", Json::array()}};
  const auto all = entities(s.get());
  ASSERT_EQ(all.size(), kept["instances"].size());
  for (std::size_t i = 0; i < all.size(); ++i) {
    if (i % 3 != 1) {
      left["instances"].push_back(kept["instances"][i]);
      continue;
    }
    ASSERT_EQ(domain_delete(s.get(), all[i]), DOMAIN_OK) << domain_error(s.get());
    domain_text name{};
    EXPECT_EQ(domain_name_of(s.get(), all[i], &name), DOMAIN_E_GONE);
  }
  const Store whole = loaded(left.dump());
  EXPECT_EQ(refs(s.get()), refs(whole.get()));
  EXPECT_EQ(checked(s.get()), checked(whole.get()));
}

TEST_P(TestCLayerGoldens, ADocumentGivenAsValuesFindsWhatItsTextFinds) {
  const Json json = Json::parse(document());
  std::deque<std::vector<domain_value>> room;
  const domain_value value = valueOf(json, room);
  const Store s = open(), read = loaded(document());
  ASSERT_EQ(domain_load_value(s.get(), &value), DOMAIN_OK) << domain_error(s.get());
  EXPECT_EQ(refs(s.get()), refs(read.get()));
  EXPECT_EQ(checked(s.get()), golden());
  // and every value the store has is given whole as its JSON is
  for (const domain_entity e : entities(read.get()))
    for (int field = 1; !Key::key_name(field - 1).empty(); ++field) {
      domain_text text{};
      domain_value whole{};
      const int status = domain_get_json(read.get(), e, field, &text);
      ASSERT_EQ(domain_get(read.get(), e, field, &whole), status) << Key::key_name(field - 1);
      if (status == DOMAIN_OK) ASSERT_EQ(jsonOf(whole).dump(), this->text(text)) << Key::key_name(field - 1);
    }
}

TEST_P(TestCLayerGoldens, ACopyAndARestoredStoreFindWhatTheFirstFinds) {
  const Store s = loaded(document());
  comeAndGo(s.get());  // some of its numbers are of entities that are gone
  const std::string first = refs(s.get()), image = saved(s.get());
  const Store copy(domain_copy(s.get()), &domain_close), again = open();
  ASSERT_NE(copy, nullptr);
  ASSERT_EQ(domain_restore(again.get(), image.data(), image.size()), DOMAIN_OK) << domain_error(again.get());
  for (const Store* other : {&copy, &again}) {
    EXPECT_EQ(entities(other->get()), entities(s.get()));
    EXPECT_EQ(saved(other->get()), image);
    EXPECT_EQ(refs(other->get()), first);
    EXPECT_EQ(checked(other->get()), golden());
  }
  EXPECT_EQ(checked(s.get()), golden());
  // so too of a store that was checked, and of one made and unmade by hand
  Json kept;
  const Store built = this->built(Json::parse(document()), kept), late = open(), byHand = open();
  const auto all = entities(built.get());
  for (std::size_t i = 1; i < all.size(); i += 3) ASSERT_EQ(domain_delete(built.get(), all[i]), DOMAIN_OK) << domain_error(built.get());
  const std::string checkedImage = saved(s.get()), builtImage = saved(built.get());
  ASSERT_EQ(domain_restore(late.get(), checkedImage.data(), checkedImage.size()), DOMAIN_OK) << domain_error(late.get());
  EXPECT_EQ(checked(late.get()), golden());
  ASSERT_EQ(domain_restore(byHand.get(), builtImage.data(), builtImage.size()), DOMAIN_OK) << domain_error(byHand.get());
  EXPECT_EQ(refs(byHand.get()), refs(built.get()));
  EXPECT_EQ(checked(byHand.get()), checked(built.get()));
}

INSTANTIATE_TEST_SUITE_P(Cases, TestCLayerGoldens, ::testing::ValuesIn(TestCLayerGoldens::cases()),
                         [](const ::testing::TestParamInfo<std::string>& info) {
                           std::string name = info.param;
                           std::replace(name.begin(), name.end(), '-', '_');
                           return name;
                         });
