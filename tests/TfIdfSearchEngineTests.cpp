#include "TfIdfSearchEngine.hpp"
#include <gtest/gtest.h>
#include <cmath>
#include <stdexcept>

namespace {
Note MakeNote(NoteId iId, const std::string& iTitle, const std::string& iContent = "") {
    return {iId, iTitle, iContent, "Категория", {}, "2026-01-01 10:00:00", "2026-01-01 10:00:00"};
}
}

TEST(TfIdfSearchEngineTest, SearchesEmptyCollection) {
    TfIdfSearchEngine engine;
    engine.BuildIndex({});
    EXPECT_TRUE(engine.SearchNotes("запрос").empty());
}

TEST(TfIdfSearchEngineTest, HandlesEmptyAndUnknownQueries) {
    TfIdfSearchEngine engine;
    engine.BuildIndex({MakeNote(1, "кот")});
    EXPECT_TRUE(engine.SearchNotes("").empty());
    EXPECT_TRUE(engine.SearchNotes("!!!").empty());
    EXPECT_TRUE(engine.SearchNotes("ракета").empty());
}

TEST(TfIdfSearchEngineTest, FindsTermsInTitleAndContent) {
    TfIdfSearchEngine engine;
    engine.BuildIndex({MakeNote(1, "Заголовок", "содержимое")});
    ASSERT_EQ(engine.SearchNotes("заголовок").size(), 1U);
    ASSERT_EQ(engine.SearchNotes("содержимое").size(), 1U);
    EXPECT_EQ(engine.SearchNotes("содержимое")[0].noteId, 1);
}

TEST(TfIdfSearchEngineTest, DoesNotSearchCategoryOrTags) {
    TfIdfSearchEngine engine;
    auto note = MakeNote(1, "кот");
    note.category = "Математика";
    note.tags = {"Экзамен"};
    engine.BuildIndex({note});
    EXPECT_TRUE(engine.SearchNotes("математика экзамен").empty());
}

TEST(TfIdfSearchEngineTest, HandlesRussianCaseAndYo) {
    TfIdfSearchEngine engine;
    engine.BuildIndex({MakeNote(1, "ЁЖ ЛЕС")});
    const auto results = engine.SearchNotes("ёж лес");
    ASSERT_EQ(results.size(), 1U);
    EXPECT_NEAR(results[0].score, 1.0, 1e-12);
    EXPECT_TRUE(engine.SearchNotes("еж").empty());
}

TEST(TfIdfSearchEngineTest, RequiresWholeWords) {
    TfIdfSearchEngine engine;
    engine.BuildIndex({MakeNote(1, "Сортировка")});
    EXPECT_TRUE(engine.SearchNotes("сорт").empty());
    EXPECT_TRUE(engine.SearchNotes("сортировки").empty());
    EXPECT_EQ(engine.SearchNotes("сортировка").size(), 1U);
}

TEST(TfIdfSearchEngineTest, CalculatesSmoothedIdfAndCosine) {
    TfIdfSearchEngine engine;
    engine.BuildIndex({MakeNote(1, "кот", "кот пёс"), MakeNote(2, "пёс", "птица"), MakeNote(3, "!!!")});
    const double rareIdf = std::log(4.0 / 2.0) + 1.0;
    const double commonIdf = std::log(4.0 / 3.0) + 1.0;
    const double expected = 2.0 * rareIdf /
        std::sqrt(4.0 * rareIdf * rareIdf + commonIdf * commonIdf);
    const auto results = engine.SearchNotes("кот");
    ASSERT_EQ(results.size(), 1U);
    EXPECT_EQ(results[0].noteId, 1);
    EXPECT_NEAR(results[0].score, expected, 1e-12);
}

TEST(TfIdfSearchEngineTest, RanksDocumentsByCosine) {
    TfIdfSearchEngine engine;
    engine.BuildIndex({MakeNote(1, "кот кот пёс"), MakeNote(2, "пёс птица"), MakeNote(3, "!!!")});
    const double rareIdf = std::log(2.0) + 1.0;
    const double commonIdf = std::log(4.0 / 3.0) + 1.0;
    const auto results = engine.SearchNotes("пёс");
    ASSERT_EQ(results.size(), 2U);
    EXPECT_EQ(results[0].noteId, 2);
    EXPECT_EQ(results[1].noteId, 1);
    EXPECT_NEAR(results[0].score, commonIdf / std::sqrt(commonIdf * commonIdf + rareIdf * rareIdf), 1e-12);
    EXPECT_GT(results[0].score, results[1].score);
}

TEST(TfIdfSearchEngineTest, UsesDocumentIdfForQuery) {
    TfIdfSearchEngine engine;
    engine.BuildIndex({MakeNote(1, "кот пёс"), MakeNote(2, "пёс"), MakeNote(3, "пёс")});
    const auto results = engine.SearchNotes("кот пёс");
    ASSERT_EQ(results.size(), 3U);
    EXPECT_EQ(results[0].noteId, 1);
    EXPECT_NEAR(results[0].score, 1.0, 1e-12);
}

TEST(TfIdfSearchEngineTest, IgnoresUnknownTermsInQueryCoordinates) {
    TfIdfSearchEngine engine;
    engine.BuildIndex({MakeNote(1, "кот")});
    const auto results = engine.SearchNotes("кот неизвестноеслово");
    ASSERT_EQ(results.size(), 1U);
    EXPECT_NEAR(results[0].score, 1.0, 1e-12);
}

TEST(TfIdfSearchEngineTest, SortsIdenticalDocumentsById) {
    TfIdfSearchEngine engine;
    engine.BuildIndex({MakeNote(9, "кот ёж"), MakeNote(2, "КОТ ЁЖ")});
    const auto results = engine.SearchNotes("кот ёж");
    ASSERT_EQ(results.size(), 2U);
    EXPECT_EQ(results[0].noteId, 2);
    EXPECT_EQ(results[1].noteId, 9);
    EXPECT_NEAR(results[0].score, 1.0, 1e-12);
    EXPECT_NEAR(results[1].score, 1.0, 1e-12);
}

TEST(TfIdfSearchEngineTest, FindsSimilarNotesAndExcludesSource) {
    TfIdfSearchEngine engine;
    engine.BuildIndex({MakeNote(1, "кот кот пёс"), MakeNote(2, "пёс птица"), MakeNote(3, "!!!")});
    const double rareIdf = std::log(2.0) + 1.0;
    const double commonIdf = std::log(4.0 / 3.0) + 1.0;
    const double expected = commonIdf * commonIdf /
        (std::sqrt(4.0 * rareIdf * rareIdf + commonIdf * commonIdf) *
         std::sqrt(rareIdf * rareIdf + commonIdf * commonIdf));
    const auto results = engine.FindSimilarNotes(1);
    ASSERT_EQ(results.size(), 1U);
    EXPECT_EQ(results[0].noteId, 2);
    EXPECT_NEAR(results[0].score, expected, 1e-12);
    EXPECT_TRUE(engine.FindSimilarNotes(3).empty());
}

TEST(TfIdfSearchEngineTest, HandlesOneNoteAndUnknownId) {
    TfIdfSearchEngine engine;
    engine.BuildIndex({MakeNote(1, "кот")});
    EXPECT_TRUE(engine.FindSimilarNotes(1).empty());
    EXPECT_THROW(engine.FindSimilarNotes(99), std::runtime_error);
}

TEST(TfIdfSearchEngineTest, RebuildRemovesOldTerms) {
    TfIdfSearchEngine engine;
    engine.BuildIndex({MakeNote(1, "кот")});
    engine.BuildIndex({MakeNote(2, "ракета")});
    EXPECT_TRUE(engine.SearchNotes("кот").empty());
    ASSERT_EQ(engine.SearchNotes("ракета").size(), 1U);
    EXPECT_EQ(engine.SearchNotes("ракета")[0].noteId, 2);
}

TEST(TfIdfSearchEngineTest, RejectsDuplicateIdsWithoutReplacingIndex) {
    TfIdfSearchEngine engine;
    engine.BuildIndex({MakeNote(1, "кот")});
    EXPECT_THROW(engine.BuildIndex({MakeNote(2, "ракета"), MakeNote(2, "пёс")}), std::runtime_error);
    EXPECT_EQ(engine.SearchNotes("кот").size(), 1U);
    EXPECT_TRUE(engine.SearchNotes("ракета").empty());
}

TEST(TfIdfSearchEngineTest, CreatesIndependentEmptyEngine) {
    TfIdfSearchEngine engine;
    engine.BuildIndex({MakeNote(1, "кот")});
    auto prepared = engine.CreateEmpty();
    EXPECT_TRUE(prepared->SearchNotes("кот").empty());
    prepared->BuildIndex({MakeNote(2, "ракета")});
    EXPECT_EQ(engine.SearchNotes("кот").size(), 1U);
    EXPECT_TRUE(engine.SearchNotes("ракета").empty());
}
