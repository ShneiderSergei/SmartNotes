#pragma once

#include "Note.hpp"
#include "SearchResult.hpp"
#include <memory>

class ISearchEngine {
public:
    virtual ~ISearchEngine() = default;
    virtual void BuildIndex(const std::vector<Note>& iNotes) = 0;
    virtual std::vector<SearchResult> SearchNotes(const std::string& iQuery) const = 0;
    virtual std::vector<SearchResult> FindSimilarNotes(NoteId iId) const = 0;
    virtual std::unique_ptr<ISearchEngine> CreateEmpty() const = 0;
};
