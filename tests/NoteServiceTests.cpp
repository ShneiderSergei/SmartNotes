#include "MemoryNoteRepository.hpp"
#include "NoteService.hpp"
#include "TfIdfSearchEngine.hpp"
#include <gtest/gtest.h>
#include <limits>

namespace {
class NoteServiceTest : public testing::Test {
protected:
    void SetUp() override {
        auto repository = std::make_unique<TestSupport::MemoryNoteRepository>();
        _repository = repository.get();
        _service = std::make_unique<NoteService>(std::move(repository), std::make_unique<TfIdfSearchEngine>());
    }

    TestSupport::MemoryNoteRepository* _repository = nullptr;
    std::unique_ptr<NoteService> _service;
};
}

TEST_F(NoteServiceTest, CreatesNoteWithUniqueIdAndDates) {
    const auto id = _service->AddNote({"Заголовок", "Текст", "ООП", {"C++"}});
    const auto& note = _service->GetNote(id);
    EXPECT_EQ(id, 1);
    EXPECT_EQ(note.title, "Заголовок");
    EXPECT_EQ(note.content, "Текст");
    EXPECT_EQ(note.createdAt.size(), 19U);
    EXPECT_EQ(note.updatedAt, note.createdAt);
    EXPECT_EQ(_repository->GetCollection().nextId, 2);
    EXPECT_EQ(_repository->GetSaveCount(), 1U);
}

TEST_F(NoteServiceTest, NormalizesFieldsAndDuplicateTags) {
    const auto id = _service->AddNote({"  Тема  ", " Текст ", "  ", {" C++ ", "c++", "ЁЖ", "ёж", ""}});
    const auto& note = _service->GetNote(id);
    EXPECT_EQ(note.title, "Тема");
    EXPECT_EQ(note.content, " Текст ");
    EXPECT_EQ(note.category, "Без категории");
    EXPECT_EQ(note.tags, (std::vector<std::string>{"C++", "ЁЖ"}));
}

TEST_F(NoteServiceTest, RejectsEmptyTitleWithoutSaving) {
    EXPECT_THROW(_service->AddNote({" \t", "Текст", "", {}}), std::runtime_error);
    EXPECT_TRUE(_service->GetNotes().empty());
    EXPECT_EQ(_repository->GetSaveCount(), 0U);
}

TEST_F(NoteServiceTest, RejectsInvalidUtf8WithoutSaving) {
    EXPECT_THROW(_service->AddNote({"Тема", std::string("\xFF", 1), "", {}}), std::runtime_error);
    EXPECT_THROW(_service->AddNote({"Тема", "", "", {std::string("\xD0", 1)}}), std::runtime_error);
    EXPECT_TRUE(_service->GetNotes().empty());
    EXPECT_EQ(_repository->GetSaveCount(), 0U);
}

TEST_F(NoteServiceTest, RejectsUnknownIds) {
    EXPECT_THROW(_service->GetNote(99), std::runtime_error);
    EXPECT_THROW(_service->UpdateNote(99, {"Тема", "", "", {}}), std::runtime_error);
    EXPECT_THROW(_service->DeleteNote(99), std::runtime_error);
    EXPECT_THROW(_service->FindSimilarNotes(99), std::runtime_error);
    EXPECT_EQ(_repository->GetSaveCount(), 0U);
}

TEST_F(NoteServiceTest, UpdatesNoteAndSearchIndex) {
    const auto id = _service->AddNote({"Алгоритмы", "сортировка", "ООП", {"C++"}});
    const auto createdAt = _service->GetNote(id).createdAt;
    _service->UpdateNote(id, {"Космос", "ракета", "Наука", {"Космос"}});
    const auto& note = _service->GetNote(id);
    EXPECT_EQ(note.id, id);
    EXPECT_EQ(note.title, "Космос");
    EXPECT_EQ(note.category, "Наука");
    EXPECT_EQ(note.tags, (std::vector<std::string>{"Космос"}));
    EXPECT_EQ(note.createdAt, createdAt);
    EXPECT_TRUE(_service->SearchNotes("сортировка").empty());
    ASSERT_EQ(_service->SearchNotes("ракета").size(), 1U);
    EXPECT_EQ(_repository->GetCollection().notes[0].content, "ракета");
}

TEST(NoteServiceConstructionTest, LoadsExistingNotesAndUpdatesModificationTime) {
    NoteCollection collection{8, {{7, "Старая тема", "кот", "ООП", {},
        "2000-01-01 10:00:00", "2000-01-01 10:00:00"}}};
    NoteService service(std::make_unique<TestSupport::MemoryNoteRepository>(collection),
                        std::make_unique<TfIdfSearchEngine>());
    EXPECT_EQ(service.SearchNotes("кот").size(), 1U);
    service.UpdateNote(7, {"Новая тема", "ракета", "ООП", {}});
    EXPECT_EQ(service.GetNote(7).createdAt, "2000-01-01 10:00:00");
    EXPECT_NE(service.GetNote(7).updatedAt, "2000-01-01 10:00:00");
    EXPECT_EQ(service.AddNote({"Тема", "", "", {}}), 8);
}

TEST_F(NoteServiceTest, DoesNotReuseDeletedIds) {
    const auto firstId = _service->AddNote({"кот", "", "", {}});
    const auto secondId = _service->AddNote({"пёс", "", "", {}});
    _service->DeleteNote(secondId);
    const auto thirdId = _service->AddNote({"ракета", "", "", {}});
    EXPECT_EQ(firstId, 1);
    EXPECT_EQ(secondId, 2);
    EXPECT_EQ(thirdId, 3);
    EXPECT_TRUE(_service->SearchNotes("пёс").empty());
    EXPECT_EQ(_repository->GetCollection().nextId, 4);
}

TEST_F(NoteServiceTest, FiltersCategoryIgnoringCase) {
    _service->AddNote({"Тема 1", "", "ООП", {}});
    _service->AddNote({"Тема 2", "", "Математика", {}});
    _service->AddNote({"Тема 3", "", "ооп", {}});
    const auto results = _service->FilterByCategory(" ОоП ");
    ASSERT_EQ(results.size(), 2U);
    EXPECT_EQ(results[0].id, 1);
    EXPECT_EQ(results[1].id, 3);
    EXPECT_TRUE(_service->FilterByCategory("Нет категории").empty());
}

TEST_F(NoteServiceTest, FiltersWholeTagsIgnoringCaseAndKeepingPunctuation) {
    _service->AddNote({"Тема 1", "", "", {"C++", "ЁЖ"}});
    _service->AddNote({"Тема 2", "", "", {"C"}});
    const auto results = _service->FilterByTag(" c++ ");
    ASSERT_EQ(results.size(), 1U);
    EXPECT_EQ(results[0].id, 1);
    EXPECT_EQ(_service->FilterByTag("ёж").size(), 1U);
    EXPECT_TRUE(_service->FilterByTag("ё").empty());
}

TEST_F(NoteServiceTest, FindsSimilarNotesUsingCurrentCollection) {
    _service->AddNote({"кот ёж", "", "", {}});
    _service->AddNote({"КОТ ЁЖ", "", "", {}});
    const auto results = _service->FindSimilarNotes(1);
    ASSERT_EQ(results.size(), 1U);
    EXPECT_EQ(results[0].noteId, 2);
    EXPECT_NEAR(results[0].score, 1.0, 1e-12);
}

TEST_F(NoteServiceTest, FailedCreationKeepsCollectionIndexAndNextId) {
    _service->AddNote({"кот", "", "", {}});
    _repository->SetSaveFailure(true);
    EXPECT_THROW(_service->AddNote({"ракета", "", "", {}}), std::runtime_error);
    ASSERT_EQ(_service->GetNotes().size(), 1U);
    EXPECT_EQ(_repository->GetCollection().nextId, 2);
    EXPECT_TRUE(_service->SearchNotes("ракета").empty());
    EXPECT_EQ(_service->SearchNotes("кот").size(), 1U);
    _repository->SetSaveFailure(false);
    EXPECT_EQ(_service->AddNote({"ракета", "", "", {}}), 2);
}

TEST_F(NoteServiceTest, FailedUpdateKeepsSavedNoteAndIndex) {
    const auto id = _service->AddNote({"кот", "", "ООП", {}});
    const auto updatedAt = _service->GetNote(id).updatedAt;
    _repository->SetSaveFailure(true);
    EXPECT_THROW(_service->UpdateNote(id, {"ракета", "", "Наука", {}}), std::runtime_error);
    EXPECT_EQ(_service->GetNote(id).title, "кот");
    EXPECT_EQ(_service->GetNote(id).updatedAt, updatedAt);
    EXPECT_EQ(_repository->GetCollection().notes[0].title, "кот");
    EXPECT_EQ(_service->SearchNotes("кот").size(), 1U);
    EXPECT_TRUE(_service->SearchNotes("ракета").empty());
}

TEST_F(NoteServiceTest, FailedDeletionKeepsSavedNoteAndIndex) {
    const auto id = _service->AddNote({"кот", "", "", {}});
    _repository->SetSaveFailure(true);
    EXPECT_THROW(_service->DeleteNote(id), std::runtime_error);
    EXPECT_EQ(_service->GetNotes().size(), 1U);
    EXPECT_EQ(_repository->GetCollection().notes.size(), 1U);
    EXPECT_EQ(_service->SearchNotes("кот").size(), 1U);
}

TEST(NoteServiceConstructionTest, RejectsNullDependencies) {
    EXPECT_THROW(NoteService(nullptr, std::make_unique<TfIdfSearchEngine>()), std::invalid_argument);
    EXPECT_THROW(NoteService(std::make_unique<TestSupport::MemoryNoteRepository>(), nullptr), std::invalid_argument);
}

TEST(NoteServiceConstructionTest, PreventsIdOverflow) {
    NoteCollection collection;
    collection.nextId = std::numeric_limits<NoteId>::max();
    NoteService service(std::make_unique<TestSupport::MemoryNoteRepository>(collection),
                        std::make_unique<TfIdfSearchEngine>());
    EXPECT_THROW(service.AddNote({"Тема", "", "", {}}), std::runtime_error);
    EXPECT_TRUE(service.GetNotes().empty());
}
