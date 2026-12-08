#include "ConsoleUI.hpp"
#include "MemoryNoteRepository.hpp"
#include "TfIdfSearchEngine.hpp"
#include <gtest/gtest.h>
#include <sstream>

namespace {
class ConsoleUITest : public testing::Test {
protected:
    void SetUp() override {
        auto repository = std::make_unique<TestSupport::MemoryNoteRepository>();
        _repository = repository.get();
        _service = std::make_unique<NoteService>(std::move(repository), std::make_unique<TfIdfSearchEngine>());
    }

    void RunCommands(const std::string& iCommands) {
        std::istringstream input(iCommands);
        std::ostringstream output;
        ConsoleUI ui(*_service, input, output);
        ui.Run();
        _output = output.str();
    }

    TestSupport::MemoryNoteRepository* _repository = nullptr;
    std::unique_ptr<NoteService> _service;
    std::string _output;
};
}

TEST_F(ConsoleUITest, ShowsEmptyListAndExits) {
    RunCommands("2\n0\n");
    EXPECT_NE(_output.find("Заметок нет."), std::string::npos);
    EXPECT_NE(_output.find("Работа завершена."), std::string::npos);
}

TEST_F(ConsoleUITest, CreatesRussianMultilineNoteAndDisplaysIt) {
    RunCommands("1\nАлгоритмы ЁЖ\nПервая строка\nВторая строка\n/конец\nООП\nC++, Ёж, c++\n3\n1\n0\n");
    ASSERT_EQ(_service->GetNotes().size(), 1U);
    const auto& note = _service->GetNote(1);
    EXPECT_EQ(note.title, "Алгоритмы ЁЖ");
    EXPECT_EQ(note.content, "Первая строка\nВторая строка");
    EXPECT_EQ(note.tags, (std::vector<std::string>{"C++", "Ёж"}));
    EXPECT_NE(_output.find("Содержимое:\nПервая строка\nВторая строка"), std::string::npos);
}

TEST_F(ConsoleUITest, EditsAllFieldsAndUpdatesSearch) {
    _service->AddNote({"Алгоритмы", "сортировка", "ООП", {"C++"}});
    RunCommands("4\n1\nКосмос\nракета\n/конец\nНаука\nПолёт\n6\nракета\n0\n");
    const auto& note = _service->GetNote(1);
    EXPECT_EQ(note.title, "Космос");
    EXPECT_EQ(note.content, "ракета");
    EXPECT_EQ(note.category, "Наука");
    EXPECT_EQ(note.tags, (std::vector<std::string>{"Полёт"}));
    EXPECT_TRUE(_service->SearchNotes("сортировка").empty());
    EXPECT_NE(_output.find("[1] Космос | сходство:"), std::string::npos);
}

TEST_F(ConsoleUITest, LeavesFieldsUnchangedOnEmptyEditInput) {
    _service->AddNote({"Тема", "Текст", "ООП", {"C++"}});
    RunCommands("4\n1\n\n\n\n\n0\n");
    const auto& note = _service->GetNote(1);
    EXPECT_EQ(note.title, "Тема");
    EXPECT_EQ(note.content, "Текст");
    EXPECT_EQ(note.category, "ООП");
    EXPECT_EQ(note.tags, (std::vector<std::string>{"C++"}));
}

TEST_F(ConsoleUITest, ClearsOptionalFieldsDuringEditing) {
    _service->AddNote({"Тема", "Текст", "ООП", {"C++"}});
    RunCommands("4\n1\n\n/конец\n-\n-\n0\n");
    const auto& note = _service->GetNote(1);
    EXPECT_TRUE(note.content.empty());
    EXPECT_EQ(note.category, "Без категории");
    EXPECT_TRUE(note.tags.empty());
}

TEST_F(ConsoleUITest, CancelsDeletionUnlessConfirmed) {
    _service->AddNote({"Тема", "Текст", "ООП", {}});
    RunCommands("5\n1\nнет\n0\n");
    EXPECT_EQ(_service->GetNotes().size(), 1U);
    EXPECT_NE(_output.find("Удаление отменено."), std::string::npos);
    RunCommands("5\n1\nДА\n0\n");
    EXPECT_TRUE(_service->GetNotes().empty());
    EXPECT_NE(_output.find("Заметка удалена."), std::string::npos);
}

TEST_F(ConsoleUITest, ShowsQueryScoresAndSimilarNotes) {
    _service->AddNote({"кот ёж", "", "ООП", {}});
    _service->AddNote({"КОТ ЁЖ", "", "ООП", {}});
    RunCommands("6\nкот ёж\n0\n");
    EXPECT_NE(_output.find("Найдено заметок: 2"), std::string::npos);
    EXPECT_NE(_output.find("сходство: 1.000000"), std::string::npos);
    RunCommands("7\n1\n0\n");
    EXPECT_NE(_output.find("[2] КОТ ЁЖ | сходство:"), std::string::npos);
    EXPECT_EQ(_output.find("[1] кот ёж | сходство:"), std::string::npos);
}

TEST_F(ConsoleUITest, FiltersByCategoryAndTag) {
    _service->AddNote({"Тема 1", "", "ООП", {"C++"}});
    _service->AddNote({"Тема 2", "", "Математика", {"C++"}});
    RunCommands("8\n1\nооп\n0\n");
    EXPECT_NE(_output.find("Количество заметок: 1"), std::string::npos);
    EXPECT_NE(_output.find("[1] Тема 1"), std::string::npos);
    EXPECT_EQ(_output.find("[2] Тема 2"), std::string::npos);
    RunCommands("8\n2\nc++\n0\n");
    EXPECT_NE(_output.find("Количество заметок: 2"), std::string::npos);
}

TEST_F(ConsoleUITest, ExplainsEmptyAndUnmatchedQueries) {
    RunCommands("6\n\n6\n!!!\n6\nнеизвестно\n0\n");
    EXPECT_NE(_output.find("Введите хотя бы одно слово или число"), std::string::npos);
    EXPECT_NE(_output.find("Подходящих заметок не найдено."), std::string::npos);
}

TEST_F(ConsoleUITest, HandlesInvalidMenuIdsFiltersAndRequiredFields) {
    RunCommands("xyz\n3\nabc\n3\n-1\n3\n999999999999999999999\n3\n99\n1\n   \n8\n9\n8\n1\n\n0\n");
    EXPECT_NE(_output.find("Неверный пункт меню."), std::string::npos);
    EXPECT_NE(_output.find("ID должен быть положительным целым числом"), std::string::npos);
    EXPECT_NE(_output.find("Заметка с таким ID не найдена."), std::string::npos);
    EXPECT_NE(_output.find("Заголовок не может быть пустым."), std::string::npos);
    EXPECT_NE(_output.find("Выберите фильтр 1 или 2."), std::string::npos);
    EXPECT_NE(_output.find("Значение фильтра не может быть пустым."), std::string::npos);
    EXPECT_NE(_output.find("Работа завершена."), std::string::npos);
}

TEST_F(ConsoleUITest, EndOfInputCancelsUnfinishedCreation) {
    RunCommands("1\nНезавершённая\nТекст\n");
    EXPECT_TRUE(_service->GetNotes().empty());
    EXPECT_EQ(_repository->GetSaveCount(), 0U);
    EXPECT_NE(_output.find("Незавершённое действие отменено."), std::string::npos);
}

TEST_F(ConsoleUITest, EndOfInputCancelsUnfinishedEditing) {
    _service->AddNote({"Старая тема", "Старый текст", "ООП", {}});
    RunCommands("4\n1\nНовая тема\nНовый текст\n");
    EXPECT_EQ(_service->GetNote(1).title, "Старая тема");
    EXPECT_EQ(_service->GetNote(1).content, "Старый текст");
    EXPECT_EQ(_repository->GetSaveCount(), 1U);
}

TEST_F(ConsoleUITest, ReportsSaveFailureAndKeepsWorking) {
    _repository->SetSaveFailure(true);
    RunCommands("1\nТема\nТекст\n/конец\nООП\nC++\n2\n0\n");
    EXPECT_TRUE(_service->GetNotes().empty());
    EXPECT_NE(_output.find("Ошибка сохранения в тестовом хранилище."), std::string::npos);
    EXPECT_NE(_output.find("Заметок нет."), std::string::npos);
    EXPECT_NE(_output.find("Работа завершена."), std::string::npos);
}

TEST_F(ConsoleUITest, RejectsInvalidUtf8Input) {
    RunCommands(std::string("1\n") + '\xFF' + "\n0\n");
    EXPECT_TRUE(_service->GetNotes().empty());
    EXPECT_NE(_output.find("Некорректная кодировка ввода."), std::string::npos);
}

TEST_F(ConsoleUITest, StopsOnBrokenInputStream) {
    std::istringstream input;
    std::ostringstream output;
    input.setstate(std::ios::badbit);
    ConsoleUI ui(*_service, input, output);
    ui.Run();
    EXPECT_NE(output.str().find("Ввод недоступен."), std::string::npos);
}
