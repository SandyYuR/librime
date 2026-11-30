//
// Copyright RIME Developers
// Distributed under the BSD License
//

#include <gtest/gtest.h>
#include <rime/candidate.h>
#include <rime/filter.h>
#include <rime/gear/uniquifier.h>
#include <rime/menu.h>
#include <rime/translation.h>

using namespace rime;

namespace {

an<SimpleCandidate> MakeCandidate(const string& text, double quality = 0.) {
  auto candidate =
      New<SimpleCandidate>("test", 0, 1, text, text + " comment", "preedit");
  candidate->set_quality(quality);
  return candidate;
}

class CountingTranslation : public FifoTranslation {
 public:
  explicit CountingTranslation(const CandidateList& candidates) {
    for (const auto& candidate : candidates)
      Append(candidate);
  }

  bool Next() override {
    if (exhausted())
      return false;
    ++next_count;
    return FifoTranslation::Next();
  }

  an<Candidate> Peek() override {
    ++peek_count;
    return FifoTranslation::Peek();
  }

  size_t next_count = 0;
  size_t peek_count = 0;
};

class HistoryObservingFilter : public Filter {
 public:
  HistoryObservingFilter() : Filter(Ticket{}) {}

  an<Translation> Apply(an<Translation> translation,
                        CandidateList* candidates) override {
    history = candidates;
    return translation;
  }

  const CandidateList* history = nullptr;
};

// Model a schema filter after uniquifier. A shadow may change only the comment
// or replace the actual text, as the simplifier does.
class ShadowTranslation : public CacheTranslation {
 public:
  ShadowTranslation(an<Translation> translation, const string& text)
      : CacheTranslation(translation), text_(text) {}

  an<Candidate> Peek() override {
    if (exhausted())
      return nullptr;
    if (!cache_) {
      if (auto candidate = translation_->Peek()) {
        cache_ = New<ShadowCandidate>(candidate, "shadow", text_,
                                      "filtered comment");
      }
    }
    return cache_;
  }

 private:
  string text_;
};

class ShadowFilter : public Filter {
 public:
  explicit ShadowFilter(const string& text = string())
      : Filter(Ticket{}), text_(text) {}

  an<Translation> Apply(an<Translation> translation, CandidateList*) override {
    return New<ShadowTranslation>(translation, text_);
  }

 private:
  string text_;
};

vector<string> Texts(const CandidateList& candidates) {
  vector<string> result;
  for (const auto& candidate : candidates)
    result.push_back(candidate->text());
  return result;
}

vector<string> AllTexts(Menu* menu) {
  vector<string> result;
  const size_t count = menu->Prepare(100);
  for (size_t index = 0; index < count; ++index) {
    auto candidate = menu->GetCandidateAt(index);
    EXPECT_NE(nullptr, candidate);
    if (candidate)
      result.push_back(candidate->text());
  }
  return result;
}

void CheckUniquifierMetadata(bool shadow_after_uniquifier) {
  auto first_single = MakeCandidate("甲", 1.);
  auto first_word = MakeCandidate("乙丙", 2.);
  auto other_single = MakeCandidate("丁", 3.);
  auto duplicate_word = MakeCandidate("乙丙", 8.);
  auto duplicate_single = MakeCandidate("甲", 9.);
  const CandidateList candidates = {first_single, first_word, other_single,
                                    duplicate_word, duplicate_single};

  Menu menu;
  auto source = New<CountingTranslation>(candidates);
  menu.AddTranslation(source);
  Uniquifier uniquifier{Ticket{}};
  menu.AddFilter(&uniquifier);
  ShadowFilter shadow;
  if (shadow_after_uniquifier)
    menu.AddFilter(&shadow);
  menu.set_single_first(true);

  // The duplicate is encountered only after the first page was published. The
  // schema's uniquifier later replaces that source-history slot with a wrapper.
  the<Page> first_page(menu.CreatePage(1, 0));
  ASSERT_TRUE(bool(first_page));
  ASSERT_EQ(size_t{1}, first_page->candidates.size());
  EXPECT_EQ(first_single,
            Candidate::GetGenuineCandidate(first_page->candidates.front()));
  EXPECT_EQ(1., first_page->candidates.front()->quality());
  EXPECT_FALSE(first_page->is_last_page);

  const vector<string> expected = {"甲", "丁", "乙丙"};
  EXPECT_EQ(expected, AllTexts(&menu));
  auto single = menu.GetCandidateAt(0);
  auto word = menu.GetCandidateAt(2);
  ASSERT_NE(nullptr, single);
  ASSERT_NE(nullptr, word);
  ASSERT_TRUE(bool(As<UniquifiedCandidate>(single)));
  ASSERT_TRUE(bool(As<UniquifiedCandidate>(word)));
  const CandidateList single_originals = {first_single, duplicate_single};
  const CandidateList word_originals = {first_word, duplicate_word};
  EXPECT_EQ(single_originals, Candidate::GetGenuineCandidates(single));
  EXPECT_EQ(word_originals, Candidate::GetGenuineCandidates(word));
  EXPECT_EQ(9., single->quality());
  EXPECT_EQ(8., word->quality());
  EXPECT_EQ("preedit", single->preedit());
  EXPECT_EQ(shadow_after_uniquifier ? "filtered comment" : "甲 comment",
            single->comment());

  the<Page> refreshed(menu.CreatePage(1, 0));
  ASSERT_TRUE(bool(refreshed));
  EXPECT_EQ(single, refreshed->candidates.front());
  EXPECT_EQ(candidates.size(), source->next_count);
}

}  // namespace

TEST(RimeSingleFirstMenuTest, ReadsOnlyAsFarAsTheRequestedSingles) {
  const CandidateList candidates = {MakeCandidate("甲乙"), MakeCandidate("丙"),
                                    MakeCandidate("丁戊"), MakeCandidate("己"),
                                    MakeCandidate("庚辛"), MakeCandidate("壬"),
                                    MakeCandidate("癸子")};
  Menu menu;
  menu.set_single_first(true);
  auto source = New<CountingTranslation>(candidates);
  menu.AddTranslation(source);
  HistoryObservingFilter observer;
  menu.AddFilter(&observer);

  EXPECT_EQ(size_t{0}, source->next_count);
  EXPECT_EQ(size_t{0}, menu.Prepare(0));
  EXPECT_EQ(size_t{0}, menu.candidate_count());
  ASSERT_NE(nullptr, menu.GetCandidateAt(0));
  EXPECT_EQ("丙", menu.GetCandidateAt(0)->text());
  EXPECT_EQ(size_t{2}, source->next_count);
  EXPECT_EQ(size_t{1}, menu.candidate_count());

  the<Page> first_page(menu.CreatePage(2, 0));
  ASSERT_TRUE(bool(first_page));
  const vector<string> first_expected = {"丙", "己"};
  EXPECT_EQ(first_expected, Texts(first_page->candidates));
  EXPECT_FALSE(first_page->is_last_page);
  EXPECT_EQ(size_t{4}, source->next_count);
  EXPECT_EQ(size_t{2}, menu.candidate_count());
  ASSERT_NE(nullptr, observer.history);
  const vector<string> history_expected = {"甲乙", "丙", "丁戊", "己"};
  EXPECT_EQ(history_expected, Texts(*observer.history));

  const size_t peeks = source->peek_count;
  the<Page> repeated(menu.CreatePage(2, 0));
  ASSERT_TRUE(bool(repeated));
  EXPECT_EQ(first_page->candidates, repeated->candidates);
  EXPECT_EQ(size_t{2}, menu.Prepare(2));
  EXPECT_EQ(size_t{4}, source->next_count);
  EXPECT_EQ(peeks, source->peek_count);

  the<Page> second_page(menu.CreatePage(2, 1));
  ASSERT_TRUE(bool(second_page));
  const vector<string> second_expected = {"壬", "甲乙"};
  EXPECT_EQ(second_expected, Texts(second_page->candidates));
  EXPECT_FALSE(second_page->is_last_page);
  EXPECT_EQ(candidates.size(), source->next_count);
  EXPECT_EQ(Texts(candidates), Texts(*observer.history));

  the<Page> third_page(menu.CreatePage(2, 2));
  ASSERT_TRUE(bool(third_page));
  const vector<string> third_expected = {"丁戊", "庚辛"};
  EXPECT_EQ(third_expected, Texts(third_page->candidates));
  EXPECT_FALSE(third_page->is_last_page);
  the<Page> last_page(menu.CreatePage(2, 3));
  ASSERT_TRUE(bool(last_page));
  const vector<string> last_expected = {"癸子"};
  EXPECT_EQ(last_expected, Texts(last_page->candidates));
  EXPECT_TRUE(last_page->is_last_page);
  the<Page> no_page(menu.CreatePage(2, 4));
  EXPECT_FALSE(bool(no_page));
  EXPECT_EQ(nullptr, menu.GetCandidateAt(candidates.size()));
  EXPECT_EQ(candidates.size(), menu.candidate_count());
  EXPECT_EQ(candidates.size(), source->next_count);
  const vector<string> all_expected = {"丙",   "己",   "壬",  "甲乙",
                                       "丁戊", "庚辛", "癸子"};
  EXPECT_EQ(all_expected, AllTexts(&menu));
}

TEST(RimeSingleFirstMenuTest, DisabledKeepsTheOriginalOrder) {
  const CandidateList candidates = {MakeCandidate("甲乙"), MakeCandidate("丙"),
                                    MakeCandidate("丁戊"), MakeCandidate("己")};
  Menu menu;
  menu.AddTranslation(New<CountingTranslation>(candidates));
  EXPECT_EQ(Texts(candidates), AllTexts(&menu));
  for (size_t index = 0; index < candidates.size(); ++index)
    EXPECT_EQ(candidates[index], menu.GetCandidateAt(index));
}

TEST(RimeSingleFirstMenuTest, EmptySourceHasNoPage) {
  Menu menu;
  auto source = New<CountingTranslation>(CandidateList{});
  menu.AddTranslation(source);
  menu.set_single_first(true);
  EXPECT_TRUE(menu.empty());
  EXPECT_EQ(size_t{0}, menu.Prepare(1));
  EXPECT_EQ(size_t{0}, menu.candidate_count());
  EXPECT_EQ(nullptr, menu.GetCandidateAt(0));
  the<Page> page(menu.CreatePage(3, 0));
  EXPECT_FALSE(bool(page));
  EXPECT_EQ(size_t{0}, source->next_count);
}

TEST(RimeSingleFirstMenuTest, AllWordsKeepTheirOrderAfterTheSourceEnds) {
  const CandidateList candidates = {
      MakeCandidate("甲乙"), MakeCandidate("丙丁"), MakeCandidate("戊己")};
  Menu menu;
  auto source = New<CountingTranslation>(candidates);
  menu.AddTranslation(source);
  menu.set_single_first(true);
  ASSERT_NE(nullptr, menu.GetCandidateAt(0));
  EXPECT_EQ(candidates.front(), menu.GetCandidateAt(0));
  EXPECT_EQ(candidates.size(), source->next_count);
  EXPECT_EQ(Texts(candidates), AllTexts(&menu));
  the<Page> page(menu.CreatePage(3, 0));
  ASSERT_TRUE(bool(page));
  EXPECT_TRUE(page->is_last_page);
}

TEST(RimeSingleFirstMenuTest, AllSinglesStayLazyAndKeepTheirOrder) {
  const CandidateList candidates = {MakeCandidate("甲"), MakeCandidate("𠀀"),
                                    MakeCandidate("乙")};
  Menu menu;
  auto source = New<CountingTranslation>(candidates);
  menu.AddTranslation(source);
  menu.set_single_first(true);
  EXPECT_EQ(size_t{1}, menu.Prepare(1));
  EXPECT_EQ(size_t{1}, source->next_count);
  EXPECT_EQ(candidates.front(), menu.GetCandidateAt(0));
  the<Page> first_page(menu.CreatePage(1, 0));
  ASSERT_TRUE(bool(first_page));
  EXPECT_FALSE(first_page->is_last_page);
  EXPECT_EQ(size_t{1}, source->next_count);
  EXPECT_EQ(size_t{2}, menu.Prepare(2));
  EXPECT_EQ(size_t{2}, source->next_count);
  EXPECT_EQ(Texts(candidates), AllTexts(&menu));
  the<Page> last_page(menu.CreatePage(1, 2));
  ASSERT_TRUE(bool(last_page));
  EXPECT_TRUE(last_page->is_last_page);
}

TEST(RimeSingleFirstMenuTest, ClassifiesTheFinalShadowAndUniquifiedText) {
  auto shadow_word =
      New<ShadowCandidate>(MakeCandidate("甲"), "simplified", "乙丙");
  auto unique_word =
      New<UniquifiedCandidate>(MakeCandidate("丁"), "uniquified", "戊己");
  auto shadow_single =
      New<ShadowCandidate>(MakeCandidate("庚辛"), "simplified", "壬");
  auto unique_single =
      New<UniquifiedCandidate>(MakeCandidate("癸子"), "uniquified", "丑");
  auto commented_single =
      New<ShadowCandidate>(shadow_single, "comment", string(), "note");
  Menu menu;
  const CandidateList candidates = {shadow_word, unique_word, commented_single,
                                    unique_single};
  menu.AddTranslation(New<CountingTranslation>(candidates));
  menu.set_single_first(true);
  const vector<string> expected = {"壬", "丑", "乙丙", "戊己"};
  EXPECT_EQ(expected, AllTexts(&menu));
  const CandidateList expected_candidates = {commented_single, unique_single,
                                             shadow_word, unique_word};
  for (size_t index = 0; index < expected_candidates.size(); ++index)
    EXPECT_EQ(expected_candidates[index], menu.GetCandidateAt(index));
}

TEST(RimeSingleFirstMenuTest,
     TerminalUniquifierKeepsLearningAndQualityMetadata) {
  CheckUniquifierMetadata(false);
}

TEST(RimeSingleFirstMenuTest, MiddleUniquifierKeepsLearningAndQualityMetadata) {
  CheckUniquifierMetadata(true);
}

TEST(RimeSingleFirstMenuTest, WithoutUniquifierKeepsDuplicateCandidates) {
  const CandidateList candidates = {MakeCandidate("甲乙"), MakeCandidate("甲"),
                                    MakeCandidate("甲乙"), MakeCandidate("甲")};
  Menu menu;
  menu.AddTranslation(New<CountingTranslation>(candidates));
  menu.set_single_first(true);
  const vector<string> expected = {"甲", "甲", "甲乙", "甲乙"};
  EXPECT_EQ(expected, AllTexts(&menu));
  const CandidateList expected_candidates = {candidates[1], candidates[3],
                                             candidates[0], candidates[2]};
  for (size_t index = 0; index < expected_candidates.size(); ++index)
    EXPECT_EQ(expected_candidates[index], menu.GetCandidateAt(index));
}

TEST(RimeSingleFirstMenuTest, DoesNotAddDeduplicationAfterSchemaTextTransform) {
  const CandidateList candidates = {MakeCandidate("甲"), MakeCandidate("乙")};
  Menu menu;
  menu.AddTranslation(New<CountingTranslation>(candidates));
  Uniquifier uniquifier{Ticket{}};
  menu.AddFilter(&uniquifier);
  ShadowFilter rewrite("丙");
  menu.AddFilter(&rewrite);
  menu.set_single_first(true);
  const vector<string> expected = {"丙", "丙"};
  EXPECT_EQ(expected, AllTexts(&menu));
  for (size_t index = 0; index < candidates.size(); ++index) {
    EXPECT_EQ(candidates[index],
              Candidate::GetGenuineCandidate(menu.GetCandidateAt(index)));
  }
}
