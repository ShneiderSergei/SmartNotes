#include "TfIdfSearchEngine.hpp"
#include <algorithm>
#include <cmath>
#include <stdexcept>
#include <unordered_set>

void TfIdfSearchEngine::BuildIndex(const std::vector<Note>& iNotes) {
    TfIdfSearchEngine prepared;
    std::unordered_map<std::string, std::size_t> documentFrequencies;
    std::vector<std::vector<std::string>> documents;
    documents.reserve(iNotes.size());
    std::unordered_set<NoteId> ids;
    for (const auto& note : iNotes) {
        if (!ids.insert(note.id).second) {
            throw std::runtime_error("Повторяющийся ID при построении поискового индекса.");
        }
        documents.push_back(_processor.Tokenize(note.GetSearchText()));
        const std::unordered_set<std::string> uniqueTerms(documents.back().begin(), documents.back().end());
        for (const auto& term : uniqueTerms) ++documentFrequencies[term];
    }
    for (const auto& entry : documentFrequencies) {
        prepared._idf[entry.first] = std::log((static_cast<double>(iNotes.size()) + 1.0) /
                                            (static_cast<double>(entry.second) + 1.0)) + 1.0;
    }
    for (std::size_t index = 0; index < iNotes.size(); ++index) {
        prepared._vectors.emplace(iNotes[index].id, prepared.MakeVector(documents[index]));
    }
    _idf.swap(prepared._idf);
    _vectors.swap(prepared._vectors);
}

TfIdfSearchEngine::SparseVector TfIdfSearchEngine::MakeVector(const std::vector<std::string>& iTokens) const {
    SparseVector result;
    if (iTokens.empty()) return result;
    for (const auto& token : iTokens) {
        if (_idf.find(token) != _idf.end()) ++result[token];
    }
    for (auto& entry : result) {
        entry.second = entry.second / static_cast<double>(iTokens.size()) * _idf.at(entry.first);
    }
    return result;
}

double TfIdfSearchEngine::CalculateCosine(const SparseVector& iLeft, const SparseVector& iRight) {
    double dot = 0.0;
    double leftSquared = 0.0;
    double rightSquared = 0.0;
    for (const auto& entry : iLeft) {
        leftSquared += entry.second * entry.second;
        const auto match = iRight.find(entry.first);
        if (match != iRight.end()) dot += entry.second * match->second;
    }
    for (const auto& entry : iRight) rightSquared += entry.second * entry.second;
    if (leftSquared == 0.0 || rightSquared == 0.0) return 0.0;
    const double score = dot / (std::sqrt(leftSquared) * std::sqrt(rightSquared));
    return std::isfinite(score) ? std::clamp(score, 0.0, 1.0) : 0.0;
}

std::vector<SearchResult> TfIdfSearchEngine::RankNotes(const SparseVector& iVector, NoteId iExcludedId) const {
    std::vector<SearchResult> results;
    for (const auto& entry : _vectors) {
        if (entry.first == iExcludedId) continue;
        const double score = CalculateCosine(iVector, entry.second);
        if (score > 0.0) results.push_back({entry.first, score});
    }
    std::sort(results.begin(), results.end(), [](const SearchResult& iLeft, const SearchResult& iRight) {
        if (iLeft.score != iRight.score) return iLeft.score > iRight.score;
        return iLeft.noteId < iRight.noteId;
    });
    return results;
}

std::vector<SearchResult> TfIdfSearchEngine::SearchNotes(const std::string& iQuery) const {
    return RankNotes(MakeVector(_processor.Tokenize(iQuery)), 0);
}

std::vector<SearchResult> TfIdfSearchEngine::FindSimilarNotes(NoteId iId) const {
    const auto found = _vectors.find(iId);
    if (found == _vectors.end()) throw std::runtime_error("Заметка с таким ID не найдена.");
    return RankNotes(found->second, iId);
}

std::unique_ptr<ISearchEngine> TfIdfSearchEngine::CreateEmpty() const {
    return std::make_unique<TfIdfSearchEngine>();
}
