#pragma once

#include "INoteRepository.hpp"
#include <stdexcept>
#include <utility>

namespace TestSupport {
class MemoryNoteRepository final : public INoteRepository {
public:
    explicit MemoryNoteRepository(NoteCollection iCollection = {})
        : _collection(std::move(iCollection)) {}

    NoteCollection LoadNotes() override { return _collection; }

    void SaveNotes(const NoteCollection& iCollection) override {
        if (_failSave) throw std::runtime_error("Ошибка сохранения в тестовом хранилище.");
        _collection = iCollection;
        ++_saveCount;
    }

    void SetSaveFailure(bool iValue) { _failSave = iValue; }
    const NoteCollection& GetCollection() const { return _collection; }
    std::size_t GetSaveCount() const { return _saveCount; }

private:
    NoteCollection _collection;
    bool _failSave = false;
    std::size_t _saveCount = 0;
};
}
