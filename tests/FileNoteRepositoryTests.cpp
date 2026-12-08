#include "FileNoteRepository.hpp"
#include <gtest/gtest.h>
#include <nlohmann/json.hpp>
#include <fstream>
#include <limits>
#include <random>
#include <stdexcept>
#ifdef _WIN32
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#endif

namespace {
class FileNoteRepositoryTest : public testing::Test {
protected:
    void SetUp() override {
        std::random_device random;
        bool created = false;
        for (int attempt = 0; attempt < 10 && !created; ++attempt) {
            _directory = std::filesystem::temp_directory_path() /
                ("smartnotes-tests-" + std::to_string(random()) + "-" + std::to_string(random()));
            created = std::filesystem::create_directory(_directory);
        }
        ASSERT_TRUE(created);
        _ownsDirectory = true;
        _path = _directory / std::filesystem::u8path("данные ЁЖ") / "notes.json";
    }

    void TearDown() override {
        if (!_ownsDirectory) return;
        std::error_code error;
        std::filesystem::remove_all(_directory, error);
    }

    NoteCollection MakeCollection() const {
        return {3, {{1, "Алгоритмы ЁЖ", "Первая строка\nВторая строка 😀", "ООП", {"C++", "Экзамен"},
                     "2026-01-01 10:00:00", "2026-01-02 11:00:00"}}};
    }

    nlohmann::json MakeJson() const {
        return {{"nextId", 2}, {"notes", nlohmann::json::array({{
            {"id", 1}, {"title", "Тема"}, {"content", "Текст"}, {"category", "ООП"},
            {"tags", {"C++"}}, {"createdAt", "2026-01-01 10:00:00"}, {"updatedAt", "2026-01-01 10:00:00"}
        }})}};
    }

    void WriteData(const std::string& iText) const {
        std::filesystem::create_directories(_path.parent_path());
        std::ofstream output(_path, std::ios::binary);
        output.exceptions(std::ios::failbit | std::ios::badbit);
        output << iText;
        output.close();
    }

    std::string ReadData() const {
        std::ifstream input(_path, std::ios::binary);
        return {std::istreambuf_iterator<char>(input), std::istreambuf_iterator<char>()};
    }

    void ExpectRejected(const std::string& iText) const {
        WriteData(iText);
        FileNoteRepository repository(_path);
        EXPECT_THROW(repository.LoadNotes(), std::runtime_error);
        EXPECT_EQ(ReadData(), iText);
    }

    std::filesystem::path _directory;
    std::filesystem::path _path;
    bool _ownsDirectory = false;
};
}

TEST_F(FileNoteRepositoryTest, CreatesEmptyStoreOnFirstRun) {
    ASSERT_FALSE(std::filesystem::exists(_path));
    FileNoteRepository repository(_path);
    const auto collection = repository.LoadNotes();
    EXPECT_TRUE(collection.notes.empty());
    EXPECT_EQ(collection.nextId, 1);
    EXPECT_TRUE(std::filesystem::is_regular_file(_path));
}

TEST_F(FileNoteRepositoryTest, PreservesAllFieldsAndUtf8BetweenInstances) {
    const auto original = MakeCollection();
    FileNoteRepository(_path).SaveNotes(original);
    const auto loaded = FileNoteRepository(_path).LoadNotes();
    ASSERT_EQ(loaded.notes.size(), 1U);
    EXPECT_EQ(loaded.nextId, original.nextId);
    EXPECT_EQ(loaded.notes[0].id, original.notes[0].id);
    EXPECT_EQ(loaded.notes[0].title, original.notes[0].title);
    EXPECT_EQ(loaded.notes[0].content, original.notes[0].content);
    EXPECT_EQ(loaded.notes[0].category, original.notes[0].category);
    EXPECT_EQ(loaded.notes[0].tags, original.notes[0].tags);
    EXPECT_EQ(loaded.notes[0].createdAt, original.notes[0].createdAt);
    EXPECT_EQ(loaded.notes[0].updatedAt, original.notes[0].updatedAt);
}

TEST_F(FileNoteRepositoryTest, ReplacesExistingStoreWithoutLeavingTemporaryFiles) {
    FileNoteRepository repository(_path);
    repository.SaveNotes(MakeCollection());
    NoteCollection changed{10, {}};
    repository.SaveNotes(changed);
    EXPECT_EQ(repository.LoadNotes().nextId, 10);
    EXPECT_TRUE(repository.LoadNotes().notes.empty());
    std::size_t files = 0;
    for (const auto& entry : std::filesystem::directory_iterator(_path.parent_path())) {
        EXPECT_EQ(entry.path().filename(), _path.filename());
        ++files;
    }
    EXPECT_EQ(files, 1U);
}

TEST_F(FileNoteRepositoryTest, RejectsBrokenAndEmptyJsonWithoutOverwriting) {
    ExpectRejected("{сломано");
    ExpectRejected("");
}

TEST_F(FileNoteRepositoryTest, RejectsMissingFields) {
    auto json = MakeJson();
    json["notes"][0].erase("content");
    ExpectRejected(json.dump());
}

TEST_F(FileNoteRepositoryTest, RejectsWrongFieldTypes) {
    auto json = MakeJson();
    json["notes"][0]["tags"] = {12};
    ExpectRejected(json.dump());
    json = MakeJson();
    json["notes"] = "не массив";
    ExpectRejected(json.dump());
}

TEST_F(FileNoteRepositoryTest, RejectsDuplicateIds) {
    auto json = MakeJson();
    json["notes"].push_back(json["notes"][0]);
    ExpectRejected(json.dump());
}

TEST_F(FileNoteRepositoryTest, RejectsNextIdNotGreaterThanExistingIds) {
    auto json = MakeJson();
    json["nextId"] = 1;
    ExpectRejected(json.dump());
}

TEST_F(FileNoteRepositoryTest, RejectsNonPositiveFractionalAndOverflowingIds) {
    for (const nlohmann::json& value : {nlohmann::json(0), nlohmann::json(-1), nlohmann::json(1.5),
                                      nlohmann::json(std::numeric_limits<std::uint64_t>::max())}) {
        auto json = MakeJson();
        json["notes"][0]["id"] = value;
        ExpectRejected(json.dump());
    }
}

TEST_F(FileNoteRepositoryTest, RejectsInvalidNextIdTypes) {
    auto json = MakeJson();
    json["nextId"] = 1.5;
    ExpectRejected(json.dump());
    json["nextId"] = std::numeric_limits<std::uint64_t>::max();
    ExpectRejected(json.dump());
}

TEST_F(FileNoteRepositoryTest, RejectsWhitespaceOnlyTitle) {
    auto json = MakeJson();
    json["notes"][0]["title"] = " \t ";
    ExpectRejected(json.dump());
}

TEST_F(FileNoteRepositoryTest, RejectsIncorrectTimestampFormat) {
    auto json = MakeJson();
    json["notes"][0]["createdAt"] = "01.01.2026";
    ExpectRejected(json.dump());
}

TEST_F(FileNoteRepositoryTest, RejectsTrailingGarbage) {
    ExpectRejected(MakeJson().dump() + " лишний текст");
}

TEST_F(FileNoteRepositoryTest, FailedSerializationKeepsOriginalFile) {
    FileNoteRepository repository(_path);
    auto collection = MakeCollection();
    repository.SaveNotes(collection);
    const auto original = ReadData();
    collection.notes[0].content = std::string("\xFF", 1);
    EXPECT_THROW(repository.SaveNotes(collection), std::runtime_error);
    EXPECT_EQ(ReadData(), original);
}

TEST_F(FileNoteRepositoryTest, FailsWhenParentPathIsAFile) {
    std::ofstream marker(_path.parent_path(), std::ios::binary);
    marker << "исходный файл";
    marker.close();
    FileNoteRepository repository(_path);
    EXPECT_THROW(repository.SaveNotes(MakeCollection()), std::runtime_error);
    EXPECT_TRUE(std::filesystem::is_regular_file(_path.parent_path()));
}

TEST_F(FileNoteRepositoryTest, FailedWindowsReplacementKeepsOriginalAndRemovesTemporaryFile) {
#ifdef _WIN32
    FileNoteRepository repository(_path);
    auto collection = MakeCollection();
    repository.SaveNotes(collection);
    const auto original = ReadData();
    HANDLE locked = CreateFileW(_path.c_str(), GENERIC_READ, FILE_SHARE_READ, nullptr,
                                OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, nullptr);
    ASSERT_NE(locked, INVALID_HANDLE_VALUE);
    collection.notes[0].title = "Новый заголовок";
    EXPECT_THROW(repository.SaveNotes(collection), std::runtime_error);
    EXPECT_TRUE(CloseHandle(locked));
    EXPECT_EQ(ReadData(), original);
    for (const auto& entry : std::filesystem::directory_iterator(_path.parent_path())) {
        EXPECT_EQ(entry.path().filename(), _path.filename());
    }
#else
    GTEST_SKIP() << "Проверка блокировки файла Windows.";
#endif
}
