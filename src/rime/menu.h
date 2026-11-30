//
// Copyright RIME Developers
// Distributed under the BSD License
//
// 2011-05-29 GONG Chen <chen.sst@gmail.com>
//
#ifndef RIME_MENU_H_
#define RIME_MENU_H_

#include <rime_api.h>
#include <rime/candidate.h>
#include <rime/common.h>

namespace rime {

struct Page {
  int page_size = 0;
  int page_no = 0;
  bool is_last_page = false;
  CandidateList candidates;
};

class Filter;
class MergedTranslation;
class Translation;

class Menu {
 public:
  RIME_DLL Menu();

  RIME_DLL void AddTranslation(an<Translation> translation);
  void AddFilter(Filter* filter);

  RIME_DLL size_t Prepare(size_t candidate_count);
  RIME_DLL Page* CreatePage(size_t page_size, size_t page_no);
  an<Candidate> GetCandidateAt(size_t index);

  // CAVEAT: returns the number of candidates currently obtained,
  // rather than the total number of available candidates.
  size_t candidate_count() const {
    return single_first_ ? candidate_order_.size() : candidates_.size();
  }

  bool empty() const;

  // Set before preparing candidates. Keep source history in its original order
  // for translators and filters; only the displayed indices are reordered.
  void set_single_first(bool value) { single_first_ = value; }

 private:
  CandidateList candidates_;
  vector<size_t> candidate_order_;
  vector<size_t> deferred_words_;
  bool single_first_ = false;
  an<MergedTranslation> merged_;
  an<Translation> result_;
};

}  // namespace rime

#endif  // RIME_MENU_H_
