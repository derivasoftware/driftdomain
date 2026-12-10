#ifndef DRIFTDOMAIN_DD_VERDICT_HPP
#define DRIFTDOMAIN_DD_VERDICT_HPP

namespace drift {
namespace dd {

/// What a change of a domain means for the instance documents written against it (DS-1045): Breaking, an instance
/// valid before may be refused after (which ones, MeaningCount tells); Checks, what the domain reports changes, not what
/// it accepts; Neutral, every instance valid before is valid after and reported alike; Cosmetic, only how the domain
/// tells it changes.
enum class Verdict { Breaking, Checks, Neutral, Cosmetic };

}  // namespace dd
}  // namespace drift

#endif
