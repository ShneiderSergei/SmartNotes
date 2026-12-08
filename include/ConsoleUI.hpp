#pragma once

#include "NoteService.hpp"
#include <iostream>

class ConsoleUI {
public:
    explicit ConsoleUI(NoteService& ioService);
    void Run();
    static void ConfigureConsole();

private:
    NoteService& _service;
    std::string ReadLine(const std::string& iPrompt) const;
    std::string ReadContent(const std::string* iCurrent = nullptr) const;
    NoteId ReadId() const;
    void AddNote();
    void ShowNote() const;
    void EditNote();
    void DeleteNote();
    void SearchNotes() const;
    void FindSimilarNotes() const;
    void FilterNotes() const;
    void ShowList(const std::vector<Note>& iNotes) const;
    void ShowResults(const std::vector<SearchResult>& iResults) const;
    static std::vector<std::string> ParseTags(const std::string& iText);
};
