#ifndef DRIFTDOMAIN_DD_INSTANCELOADER_HPP
#define DRIFTDOMAIN_DD_INSTANCELOADER_HPP

#include "drift/dd/Instance.hpp"
#include "drift/dd/Json.hpp"
#include "drift/dd/Model.hpp"
#include "drift/dd/Workspace.hpp"
#include "drift/dd/store/Reopenings.hpp"

namespace drift {
namespace dd {

/// A dd-ir/0 instance document loaded into a workspace: each instance's kind found by its qualified name (an unknown
/// kind kept, for the free checks to report), its attributes, refs, history and location checked for their shape.
class InstanceLoader {
 public:
  InstanceLoader(Model& model, Workspace& workspace) : model_(model), workspace_(workspace) {}

  /// LoadError when the document or an instance breaks the contract.
  void load(const Json& document);

 private:
  /// How each kind the document writes adds up an instance written again: its text attributes join, its lists gather.
  store::Reopenings::Specs specs(const Json& document) const;
  Instance instance(const Json& written) const;
  static void refs(const Instance& instance);
  /// Its ref_locations, {ref: {target: {file, line}}}, or a LoadError (DS-1048).
  static void refLocations(const Instance& instance);
  /// Whether a location is written {file, line}.
  static bool located(const Json& location);
  static void location(const Json& written, Instance& instance);

  Model& model_;
  Workspace& workspace_;
};

}  // namespace dd
}  // namespace drift

#endif  // DRIFTDOMAIN_DD_INSTANCELOADER_HPP
