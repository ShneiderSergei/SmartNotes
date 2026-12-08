#include "NoteService.hpp"
#include <algorithm>
#include <ctime>
#include <iomanip>
#include <limits>
#include <sstream>
#include <stdexcept>
#include <unordered_set>

NoteService::NoteService(std::unique_ptr<INoteRepository> iRepository,
                         std::unique_ptr<ISearchEngine> iSearchEngine)
    : _repository(std::move(iRepository)), _searchEngine(std::move(iSearchEngine)) {
    if (!_repository || !_searchEngine) throw std::invalid_argument("Компоненты приложения не заданы.");
    _collection = _repository->LoadNotes();
    _searchEngine->BuildIndex(_collection.notes);
}

const std::vector<Note>& NoteService::GetNotes() const { return _collection.notes; }

const Note& NoteService::GetNote(NoteId iId) const {
    const auto found = std::find_if(_collection.notes.begin(), _collection.notes.end(),
                                   [iId](const Note& iNote) { return iNote.id == iId; });
    if (found == _collection.notes.end()) throw std::runtime_error("Заметка с таким ID не найдена.");
    return *found;
}

NoteData NoteService::NormalizeData(const NoteData& iData) {
    if (!TextProcessor::IsValidUtf8(iData.title) || !TextProcessor::IsValidUtf8(iData.content) ||
        !TextProcessor::IsValidUtf8(iData.category)) {
        throw std::runtime_error("Текст должен быть в кодировке UTF-8.");
    }
    NoteData data = iData;
    data.title = TextProcessor::Trim(data.title);
    data.category = TextProcessor::Trim(data.category);
    if (data.title.empty()) throw std::runtime_error("Заголовок не может быть пустым.");
    if (data.category.empty()) data.category = "Без категории";
    TextProcessor processor;
    std::unordered_set<std::string> seen;
    data.tags.clear();
    for (const auto& tag : iData.tags) {
        if (!TextProcessor::IsValidUtf8(tag)) throw std::runtime_error("Теги должны быть в кодировке UTF-8.");
        const auto clean = TextProcessor::Trim(tag);
        if (!clean.empty() && seen.insert(processor.NormalizeLabel(clean)).second) data.tags.push_back(clean);
    }
    return data;
}

std::string NoteService::GetCurrentTimestamp() {
    const auto now = std::time(nullptr);
    std::tm local{};
#ifdef _WIN32
    if (localtime_s(&local, &now) != 0) throw std::runtime_error("Не удалось получить текущее время.");
#else
    if (!localtime_r(&now, &local)) throw std::runtime_error("Не удалось получить текущее время.");
#endif
    std::ostringstream stream;
    stream << std::put_time(&local, "%Y-%m-%d %H:%M:%S");
    return stream.str();
}

void NoteService::CommitChanges(NoteCollection iCollection) {
    auto preparedSearch = _searchEngine->CreateEmpty();
    preparedSearch->BuildIndex(iCollection.notes);
    _repository->SaveNotes(iCollection);
    _collection.notes.swap(iCollection.notes);
    _collection.nextId = iCollection.nextId;
    _searchEngine.swap(preparedSearch);
}

NoteId NoteService::AddNote(const NoteData& iData) {
    const auto data = NormalizeData(iData);
    if (_collection.nextId == std::numeric_limits<NoteId>::max()) {
        throw std::runtime_error("Диапазон ID исчерпан. Нельзя создать заметку.");
    }
    NoteCollection prepared = _collection;
    const NoteId id = prepared.nextId++;
    const auto now = GetCurrentTimestamp();
    prepared.notes.push_back({id, data.title, data.content, data.category, data.tags, now, now});
    CommitChanges(std::move(prepared));
    return id;
}

void NoteService::UpdateNote(NoteId iId, const NoteData& iData) {
    GetNote(iId);
    const auto data = NormalizeData(iData);
    NoteCollection prepared = _collection;
    for (auto& note : prepared.notes) {
        if (note.id != iId) continue;
        note.title = data.title;
        note.content = data.content;
        note.category = data.category;
        note.tags = data.tags;
        note.updatedAt = GetCurrentTimestamp();
        break;
    }
    CommitChanges(std::move(prepared));
}

void NoteService::DeleteNote(NoteId iId) {
    GetNote(iId);
    NoteCollection prepared = _collection;
    prepared.notes.erase(std::remove_if(prepared.notes.begin(), prepared.notes.end(),
        [iId](const Note& iNote) { return iNote.id == iId; }), prepared.notes.end());
    CommitChanges(std::move(prepared));
}

std::vector<Note> NoteService::FilterByCategory(const std::string& iCategory) const {
    const auto label = _processor.NormalizeLabel(iCategory);
    std::vector<Note> result;
    for (const auto& note : _collection.notes) {
        if (_processor.NormalizeLabel(note.category) == label) result.push_back(note);
    }
    return result;
}

std::vector<Note> NoteService::FilterByTag(const std::string& iTag) const {
    const auto label = _processor.NormalizeLabel(iTag);
    std::vector<Note> result;
    for (const auto& note : _collection.notes) {
        if (std::any_of(note.tags.begin(), note.tags.end(), [&](const std::string& iValue) {
                return _processor.NormalizeLabel(iValue) == label;
            })) result.push_back(note);
    }
    return result;
}

std::vector<SearchResult> NoteService::SearchNotes(const std::string& iQuery) const {
    return _searchEngine->SearchNotes(iQuery);
}

std::vector<SearchResult> NoteService::FindSimilarNotes(NoteId iId) const {
    GetNote(iId);
    return _searchEngine->FindSimilarNotes(iId);
}
