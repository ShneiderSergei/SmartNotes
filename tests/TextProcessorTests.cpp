#include "TextProcessor.hpp"
#include <gtest/gtest.h>

TEST(TextProcessorTest, NormalizesRussianAndEnglishCase) {
    TextProcessor processor;
    const std::vector<std::string> expected{"привет", "hello", "ёж"};
    EXPECT_EQ(processor.Tokenize("ПРИВЕТ Hello ЁЖ"), expected);
}

TEST(TextProcessorTest, TreatsPunctuationAsSeparators) {
    TextProcessor processor;
    const std::vector<std::string> expected{"кот", "пёс", "c", "tf", "idf"};
    EXPECT_EQ(processor.Tokenize("кот,пёс! C++ TF-IDF"), expected);
}

TEST(TextProcessorTest, PreservesDigitsInWords) {
    TextProcessor processor;
    const std::vector<std::string> expected{"c17", "2026", "тема2"};
    EXPECT_EQ(processor.Tokenize("C17 2026 ТЕМА2"), expected);
}

TEST(TextProcessorTest, HandlesEmptyTextAndPunctuation) {
    TextProcessor processor;
    EXPECT_TRUE(processor.Tokenize("").empty());
    EXPECT_TRUE(processor.Tokenize("!? — ... \t\n").empty());
}

TEST(TextProcessorTest, KeepsDifferentWordFormsSeparate) {
    TextProcessor processor;
    const std::vector<std::string> expected{"сорт", "сортировка", "сортировки"};
    EXPECT_EQ(processor.Tokenize("сорт сортировка сортировки"), expected);
}

TEST(TextProcessorTest, DistinguishesYoFromYe) {
    TextProcessor processor;
    const std::vector<std::string> expected{"ёж", "еж"};
    EXPECT_EQ(processor.Tokenize("ЁЖ ЕЖ"), expected);
}

TEST(TextProcessorTest, NormalizesLabelsWithoutRemovingPunctuation) {
    TextProcessor processor;
    EXPECT_EQ(processor.NormalizeLabel("  C++ ЁЖ \t"), "c++ ёж");
    EXPECT_NE(processor.NormalizeLabel("C++"), processor.NormalizeLabel("C"));
}

TEST(TextProcessorTest, TrimsWhitespace) {
    EXPECT_EQ(TextProcessor::Trim(" \tЗаметка\r\n"), "Заметка");
    EXPECT_TRUE(TextProcessor::Trim(" \t\r\n").empty());
    EXPECT_EQ(TextProcessor::Trim("два слова"), "два слова");
}

TEST(TextProcessorTest, AcceptsValidUtf8IncludingEmoji) {
    EXPECT_TRUE(TextProcessor::IsValidUtf8("Текст Ёж Hello 😀"));
    EXPECT_TRUE(TextProcessor::IsValidUtf8(""));
}

TEST(TextProcessorTest, RejectsInvalidUtf8Sequences) {
    EXPECT_FALSE(TextProcessor::IsValidUtf8(std::string("\xC0\xAF", 2)));
    EXPECT_FALSE(TextProcessor::IsValidUtf8(std::string("\xD0", 1)));
    EXPECT_FALSE(TextProcessor::IsValidUtf8(std::string("\xED\xA0\x80", 3)));
    EXPECT_FALSE(TextProcessor::IsValidUtf8(std::string("\xF4\x90\x80\x80", 4)));
}

TEST(TextProcessorTest, UsesInvalidBytesAsTokenSeparators) {
    TextProcessor processor;
    const std::vector<std::string> expected{"one", "two"};
    EXPECT_EQ(processor.Tokenize(std::string("one") + '\xFF' + "two"), expected);
}
