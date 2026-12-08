#pragma once

#include "INoteRepository.hpp"
#include <filesystem>

class FileNoteRepository final : public INoteRepository {
public:
    explicit FileNoteRepository(std::filesystem::path iPath);
    NoteCollection LoadNotes() override;
    void SaveNotes(const NoteCollection& iCollection) override;

private:
    std::filesystem::path _path;
};
