//
// Copyright RIME Developers
// Distributed under the BSD License
//
// 2014-11-19 Chen Gong <chen.sst@gmail.com>
//
#ifndef RIME_SINGLE_CHAR_FILTER_H_
#define RIME_SINGLE_CHAR_FILTER_H_

#include <rime/filter.h>

namespace rime {

class SingleCharFilter : public Filter {
 public:
  explicit SingleCharFilter(const Ticket& ticket);

  virtual an<Translation> Apply(an<Translation> translation,
                                CandidateList* candidates);
};

// Single characters first, then words, for every kind of candidate (the filter
// above only handles table candidates). It is not listed in a schema: the
// engine adds it after the schema's filters while the option
// kSingleFirstOption is on. The whole candidate stream is reordered, but only
// as far as it is read: a candidate is looked for when it is needed.
class SingleFirstFilter : public Filter {
 public:
  // The context option that switches the reordering on.
  static constexpr const char* kSingleFirstOption = "_single_first";

  explicit SingleFirstFilter(const Ticket& ticket);

  virtual an<Translation> Apply(an<Translation> translation,
                                CandidateList* candidates);
};

}  // namespace rime

#endif  // RIME_SINGLE_CHAR_FILTER_H_
