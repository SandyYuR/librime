//
// Copyright RIME Developers
// Distributed under the BSD License
//
// 2011-05-29 GONG Chen <chen.sst@gmail.com>
//
#include <algorithm>
#include <iterator>
#include <utf8.h>
#include <rime/filter.h>
#include <rime/menu.h>
#include <rime/translation.h>

namespace rime {

Menu::Menu() : merged_(new MergedTranslation(candidates_)), result_(merged_) {}

void Menu::AddTranslation(an<Translation> translation) {
  *merged_ += translation;
  DLOG(INFO) << merged_->size() << " translations added.";
}

void Menu::AddFilter(Filter* filter) {
  result_ = filter->Apply(result_, &candidates_);
}

size_t Menu::Prepare(size_t requested) {
  DLOG(INFO) << "preparing " << requested << " candidates.";
  while (candidate_count() < requested && !result_->exhausted()) {
    if (auto cand = result_->Peek()) {
      const size_t index = candidates_.size();
      candidates_.push_back(cand);
      if (single_first_) {
        const string& text = cand->text();
        if (utf8::unchecked::distance(text.begin(), text.end()) == 1)
          candidate_order_.push_back(index);
        else
          deferred_words_.push_back(index);
      }
    }
    // Filters such as uniquifier consult and can replace earlier source
    // candidates during Next(). Store before advancing, as in the normal path,
    // and retain indices so later merges are visible in the displayed menu.
    result_->Next();
  }
  if (single_first_ && result_->exhausted() && !deferred_words_.empty()) {
    candidate_order_.insert(candidate_order_.end(), deferred_words_.begin(),
                            deferred_words_.end());
    deferred_words_.clear();
  }
  return candidate_count();
}

Page* Menu::CreatePage(size_t page_size, size_t page_no) {
  size_t start_pos = page_size * page_no;
  size_t end_pos = start_pos + page_size;
  if (end_pos > candidate_count()) {
    if (result_->exhausted())
      end_pos = candidate_count();
    else
      end_pos = Prepare(end_pos);
    if (start_pos >= end_pos)
      return NULL;
    end_pos = (std::min)(start_pos + page_size, end_pos);
  }
  Page* page = new Page;
  if (!page)
    return NULL;
  page->page_size = page_size;
  page->page_no = page_no;
  page->is_last_page = result_->exhausted() && (end_pos == candidate_count());
  for (size_t i = start_pos; i < end_pos; ++i)
    page->candidates.push_back(GetCandidateAt(i));
  return page;
}

an<Candidate> Menu::GetCandidateAt(size_t index) {
  if (index >= candidate_count() && index >= Prepare(index + 1)) {
    return nullptr;
  }
  return candidates_[single_first_ ? candidate_order_[index] : index];
}

bool Menu::empty() const {
  return candidate_count() == 0 && result_->exhausted();
}

}  // namespace rime
