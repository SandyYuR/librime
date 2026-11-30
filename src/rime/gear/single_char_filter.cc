//
// Copyright RIME Developers
// Distributed under the BSD License
//
// 2014-11-19 Chen Gong <chen.sst@gmail.com>
//
#include <utf8.h>
#include <rime/candidate.h>
#include <rime/translation.h>
#include <rime/gear/single_char_filter.h>
#include <rime/gear/translator_commons.h>

namespace rime {

static inline size_t unistrlen(const string& text) {
  return utf8::unchecked::distance(text.c_str(), text.c_str() + text.length());
}

class SingleCharFirstTranslation : public PrefetchTranslation {
 public:
  SingleCharFirstTranslation(an<Translation> translation);

 private:
  bool Rearrange();
};

SingleCharFirstTranslation::SingleCharFirstTranslation(
    an<Translation> translation)
    : PrefetchTranslation(translation) {
  Rearrange();
}

bool SingleCharFirstTranslation::Rearrange() {
  if (exhausted()) {
    return false;
  }
  CandidateQueue top;
  CandidateQueue bottom;
  while (!translation_->exhausted()) {
    auto cand = translation_->Peek();
    auto phrase = As<Phrase>(Candidate::GetGenuineCandidate(cand));
    if (!phrase ||
        (phrase->type() != "table" && phrase->type() != "user_table")) {
      break;
    }
    if (unistrlen(cand->text()) == 1) {
      top.push_back(cand);
    } else {
      bottom.push_back(cand);
    }
    translation_->Next();
  }
  cache_.splice(cache_.end(), top);
  cache_.splice(cache_.end(), bottom);
  return !cache_.empty();
}

// Single characters first, then words, over the whole candidate stream.
//
// Nothing is read when the translation is created. A candidate is produced on
// demand: if a single character is waiting it is next, otherwise the source is
// read forward until one turns up, and the words passed over on the way are
// held back. Only when the source is exhausted do the held-back words follow,
// in their original order. Each group keeps its original order, and the cost
// grows with how far the user pages, not with the length of the list.
class SingleFirstTranslation : public Translation {
 public:
  explicit SingleFirstTranslation(an<Translation> translation)
      : translation_(translation) {
    set_exhausted(!translation_ || translation_->exhausted());
  }

  virtual bool Next();
  virtual an<Candidate> Peek();

 private:
  // Makes sure `ready_` holds the candidate that comes next, if there is one.
  void Fill();

  an<Translation> translation_;
  an<Candidate> ready_;
  CandidateQueue words_;
};

void SingleFirstTranslation::Fill() {
  if (ready_) {
    return;
  }
  while (translation_ && !translation_->exhausted()) {
    auto cand = translation_->Peek();
    translation_->Next();
    if (!cand) {
      continue;
    }
    // The text shown for the candidate, not the wrapper around it: a shadow
    // comment candidate carries the same text as its genuine candidate.
    if (unistrlen(Candidate::GetGenuineCandidate(cand)->text()) == 1) {
      ready_ = cand;
      return;
    }
    words_.push_back(cand);
  }
  // A word is held back until every single character of the stream has been
  // put in front of it, so no rendered page can show a word above a single
  // character that comes later.
  if (!words_.empty()) {
    ready_ = words_.front();
    words_.pop_front();
  }
}

an<Candidate> SingleFirstTranslation::Peek() {
  if (exhausted()) {
    return nullptr;
  }
  // Only report: a peek may be asked repeatedly and must not keep reading the
  // source, or the held-back words would be exposed before the stream ends.
  return ready_;
}

bool SingleFirstTranslation::Next() {
  if (exhausted()) {
    return false;
  }
  // The next candidate is found lazily; the stream is finished only when the
  // source and the held-back words have both run out.
  ready_.reset();
  Fill();
  if (!ready_) {
    set_exhausted(true);
  }
  return true;
}

SingleCharFilter::SingleCharFilter(const Ticket& ticket) : Filter(ticket) {}

an<Translation> SingleCharFilter::Apply(an<Translation> translation,
                                        CandidateList*) {
  return New<SingleCharFirstTranslation>(translation);
}

SingleFirstFilter::SingleFirstFilter(const Ticket& ticket) : Filter(ticket) {}

an<Translation> SingleFirstFilter::Apply(an<Translation> translation,
                                         CandidateList*) {
  return New<SingleFirstTranslation>(translation);
}

}  // namespace rime
