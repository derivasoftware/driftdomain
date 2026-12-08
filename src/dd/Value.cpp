#include "drift/dd/Value.hpp"

#include <utility>

#include "drift/dd/Absent.hpp"

namespace drift {
namespace dd {

Value Value::boolean(bool truth) {
  Value v;
  v.truth = truth;
  return v;
}

Value Value::ofEntity(int instance) {
  Value v;
  v.form = Form::Entity;
  v.entity = instance;
  return v;
}

Value Value::ofSet(std::vector<int> instances) {
  Value v;
  v.form = Form::Set;
  v.set = std::move(instances);
  return v;
}

Value Value::ofText(std::string text) {
  Value v;
  v.form = Form::Text;
  v.text = std::move(text);
  return v;
}

Value Value::ofList(Json items) {
  Value v;
  v.form = Form::List;
  v.raw = std::move(items);
  return v;
}

Value Value::ofNumber(double number, Json raw) {
  Value v;
  v.form = Form::Number;
  v.number = number;
  v.raw = std::move(raw);
  return v;
}

Value Value::literal(const Json& written) {
  if (written.is_null()) throw Absent{};
  if (written.is_boolean()) {
    Value v = boolean(written.get<bool>());
    v.raw = written;
    return v;
  }
  if (written.is_number()) return ofNumber(written.get<double>(), written);
  if (written.is_array() || written.is_object()) return ofList(written);  // a list, or a record: its fields read as t.from
  Value v = ofText(written.get<std::string>());
  v.raw = written;
  return v;
}

bool Value::holds() const {
  if (form == Form::Bool) return truth;
  if (form == Form::Set) return !set.empty();
  return true;
}

std::string Value::textOf(const Json& written) {
  if (written.is_string()) return written.get<std::string>();
  if (written.is_boolean()) return written.get<bool>() ? "true" : "false";
  if (written.is_null()) return "";
  if (!written.is_array()) return written.dump(-1, ' ', false);
  std::string out;
  for (std::size_t i = 0; i < written.size(); ++i) out += (i ? ", " : "") + textOf(written[i]);
  return out;
}

}  // namespace dd
}  // namespace drift
