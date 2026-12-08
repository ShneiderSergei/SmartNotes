#pragma once

#include "ISearchEngine.hpp"
#include "TextProcessor.hpp"
#include <unordered_map>

class TfIdfSearchEngine final : public ISearchEngine {
public:
    void BuildIndex(const std::vector<Note>& iNotes) override;
    std::vector<SearchResult> SearchNotes(const std::string& iQuery) const override;
    std::vector<SearchResult> FindSimilarNotes(NoteId iId) const override;
    std::unique_ptr<ISearchEngine> CreateEmpty() const override;

private:
    using SparseVector = std::unordered_map<std::string, double>;
    TextProcessor _processor;
    std::unordered_map<std::string, double> _idf;
    std::unordered_map<NoteId, SparseVector> _vectors;

    SparseVector MakeVector(const std::vector<std::string>& iTokens) const;
    std::vector<SearchResult> RankNotes(const SparseVector& iVector, NoteId iExcludedId) const;
    static double CalculateCosine(const SparseVector& iLeft, const SparseVector& iRight);
};
