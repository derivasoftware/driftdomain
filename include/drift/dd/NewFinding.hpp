#ifndef DRIFTDOMAIN_DD_NEWFINDING_HPP
#define DRIFTDOMAIN_DD_NEWFINDING_HPP

#include <string>

namespace drift {
namespace dd {

/// A finding the later version of a domain reports over an instance document and the earlier does not (DS-1045), with
/// no place, and what it is put down to: "schema" (a predicted hit on its subject), "check" (a check or a code of its
/// code added or changed), or "" when neither, with the key of that change; `fallback` when no hit on its subject is
/// the one its code names, so the key is what reaches it or its first hit.
struct NewFinding {
  std::string code;
  std::string subject;
  std::string message;
  std::string cause;
  std::string key;
  bool fallback = false;
};

}  // namespace dd
}  // namespace drift

#endif
