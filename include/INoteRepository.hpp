#pragma once

#include "Note.hpp"

class INoteRepository {
public:
    virtual ~INoteRepository() = default;
    virtual NoteCollection LoadNotes() = 0;
    virtual void SaveNotes(const NoteCollection& iCollection) = 0;
};
