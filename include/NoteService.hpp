#pragma once

#include "INoteRepository.hpp"
#include "ISearchEngine.hpp"
#include "TextProcessor.hpp"
#include <memory>

class NoteService {
public:
    NoteService(std::unique_ptr<INoteRepository> iRepository,
                std::unique_ptr<ISearchEngine> iSearchEngine);
    const std::vector<Note>& GetNotes() const;
    const Note& GetNote(NoteId iId) const;
    NoteId AddNote(const NoteData& iData);
    void UpdateNote(NoteId iId, const NoteData& iData);
    void DeleteNote(NoteId iId);
    std::vector<Note> FilterByCategory(const std::string& iCategory) const;
    std::vector<Note> FilterByTag(const std::string& iTag) const;
    std::vector<SearchResult> SearchNotes(const std::string& iQuery) const;
    std::vector<SearchResult> FindSimilarNotes(NoteId iId) const;

private:
    std::unique_ptr<INoteRepository> _repository;
    std::unique_ptr<ISearchEngine> _searchEngine;
    NoteCollection _collection;
    TextProcessor _processor;

    void CommitChanges(NoteCollection iCollection);
    static NoteData NormalizeData(const NoteData& iData);
    static std::string GetCurrentTimestamp();
};
