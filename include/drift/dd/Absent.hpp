#ifndef DRIFTDOMAIN_DD_ABSENT_HPP
#define DRIFTDOMAIN_DD_ABSENT_HPP


namespace drift {
namespace dd {

/// Thrown when an expression reads an absent optional: the rule or the check is skipped for that binding.
struct Absent {};

}  // namespace dd
}  // namespace drift

#endif  // DRIFTDOMAIN_DD_ABSENT_HPP
