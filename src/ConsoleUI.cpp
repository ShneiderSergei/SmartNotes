#include "ConsoleUI.hpp"
#include "TextProcessor.hpp"
#include <charconv>
#include <iomanip>
#include <limits>
#include <stdexcept>
#ifdef _WIN32
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#endif

namespace {
struct InputEnded {};

std::string JoinTags(const std::vector<std::string>& iTags) {
    std::string result;
    for (const auto& tag : iTags) {
        if (!result.empty()) result += ", ";
        result += tag;
    }
    return result.empty() ? "нет" : result;
}
}

ConsoleUI::ConsoleUI(NoteService& ioService, std::istream& ioInput, std::ostream& ioOutput)
    : _service(ioService), _input(ioInput), _output(ioOutput) {}

void ConsoleUI::ConfigureConsole() {
#ifdef _WIN32
    SetConsoleCP(CP_UTF8);
    SetConsoleOutputCP(CP_UTF8);
#endif
}

std::string ConsoleUI::ReadLine(const std::string& iPrompt) const {
    _output << iPrompt << std::flush;
    std::string line;
#ifdef _WIN32
    const HANDLE input = GetStdHandle(STD_INPUT_HANDLE);
    DWORD mode = 0;
    if (&_input == &std::cin && GetConsoleMode(input, &mode)) {
        std::wstring wideLine;
        while (true) {
            wchar_t buffer[256];
            DWORD count = 0;
            if (!ReadConsoleW(input, buffer, 256, &count, nullptr)) {
                _input.setstate(std::ios::badbit);
                throw std::runtime_error("Ошибка чтения консоли Windows.");
            }
            if (count == 0 || (wideLine.empty() && buffer[0] == 0x1A)) throw InputEnded{};
            wideLine.append(buffer, count);
            if (wideLine.find(L'\n') != std::wstring::npos) break;
        }
        wideLine.resize(wideLine.find(L'\n'));
        if (!wideLine.empty() && wideLine.back() == L'\r') wideLine.pop_back();
        if (wideLine.empty()) return {};
        if (wideLine.size() > static_cast<std::size_t>(std::numeric_limits<int>::max())) {
            throw std::runtime_error("Строка ввода слишком длинная.");
        }
        const int length = WideCharToMultiByte(CP_UTF8, WC_ERR_INVALID_CHARS, wideLine.data(),
            static_cast<int>(wideLine.size()), nullptr, 0, nullptr, nullptr);
        if (length == 0) throw std::runtime_error("Некорректные символы Unicode во вводе.");
        line.resize(static_cast<std::size_t>(length));
        if (!WideCharToMultiByte(CP_UTF8, WC_ERR_INVALID_CHARS, wideLine.data(),
            static_cast<int>(wideLine.size()), line.data(), length, nullptr, nullptr)) {
            throw std::runtime_error("Не удалось преобразовать ввод в UTF-8.");
        }
        return line;
    }
#endif
    if (!std::getline(_input, line)) {
        if (_input.eof()) throw InputEnded{};
        throw std::runtime_error("Ошибка чтения ввода.");
    }
    if (!line.empty() && line.back() == '\r') line.pop_back();
    if (!TextProcessor::IsValidUtf8(line)) {
        throw std::runtime_error("Некорректная кодировка ввода. Используйте UTF-8.");
    }
    return line;
}

NoteId ConsoleUI::ReadId() const {
    const auto line = TextProcessor::Trim(ReadLine("Введите ID заметки: "));
    NoteId id = 0;
    const auto parsed = std::from_chars(line.data(), line.data() + line.size(), id);
    if (parsed.ec != std::errc{} || parsed.ptr != line.data() + line.size() || id <= 0) {
        throw std::runtime_error("ID должен быть положительным целым числом допустимого диапазона.");
    }
    return id;
}

std::string ConsoleUI::ReadContent(const std::string* iCurrent) const {
    _output << "Содержимое (несколько строк; отдельная строка /конец завершает ввод).\n";
    if (iCurrent) {
        _output << "Пустая первая строка — оставить текст; /конец сразу — очистить текст.\n";
    }
    std::string content;
    bool first = true;
    while (true) {
        const auto line = ReadLine("> ");
        if (first && iCurrent && line.empty()) return *iCurrent;
        if (line == "/конец") return content;
        if (!first) content += '\n';
        content += line;
        first = false;
    }
}

std::vector<std::string> ConsoleUI::ParseTags(const std::string& iText) {
    std::vector<std::string> tags;
    std::size_t start = 0;
    while (start <= iText.size()) {
        const auto end = iText.find(',', start);
        const auto tag = TextProcessor::Trim(iText.substr(start, end == std::string::npos ? end : end - start));
        if (!tag.empty()) tags.push_back(tag);
        if (end == std::string::npos) break;
        start = end + 1;
    }
    return tags;
}

void ConsoleUI::AddNote() {
    NoteData data;
    data.title = ReadLine("Заголовок (обязательно): ");
    if (TextProcessor::Trim(data.title).empty()) throw std::runtime_error("Заголовок не может быть пустым.");
    data.content = ReadContent();
    data.category = ReadLine("Категория (пусто — Без категории): ");
    data.tags = ParseTags(ReadLine("Теги через запятую (можно оставить пустыми): "));
    const auto id = _service.AddNote(data);
    _output << "Заметка создана. ID: " << id << ".\n";
}

void ConsoleUI::ShowList(const std::vector<Note>& iNotes) const {
    if (iNotes.empty()) {
        _output << "Заметок нет.\n";
        return;
    }
    _output << "Количество заметок: " << iNotes.size() << "\n";
    for (const auto& note : iNotes) {
        _output << "[" << note.id << "] " << note.title << "\n"
                  << "  Категория: " << note.category << "; теги: " << JoinTags(note.tags) << "\n"
                  << "  Создана: " << note.createdAt << "; изменена: " << note.updatedAt << "\n";
    }
}

void ConsoleUI::ShowNote() const {
    const auto& note = _service.GetNote(ReadId());
    _output << "\nID: " << note.id << "\nЗаголовок: " << note.title
              << "\nКатегория: " << note.category << "\nТеги: " << JoinTags(note.tags)
              << "\nСоздана: " << note.createdAt << "\nИзменена: " << note.updatedAt
              << "\nСодержимое:\n" << note.content << "\n";
}

void ConsoleUI::EditNote() {
    const Note note = _service.GetNote(ReadId());
    _output << "Редактирование «" << note.title << "». Пустое поле — без изменений.\n";
    NoteData data{note.title, note.content, note.category, note.tags};
    const auto title = ReadLine("Новый заголовок: ");
    if (!title.empty()) data.title = title;
    data.content = ReadContent(&note.content);
    const auto category = ReadLine("Новая категория (- — Без категории): ");
    if (!category.empty()) data.category = category == "-" ? "" : category;
    const auto tags = ReadLine("Новые теги через запятую (- — удалить все теги): ");
    if (!tags.empty()) data.tags = tags == "-" ? std::vector<std::string>{} : ParseTags(tags);
    _service.UpdateNote(note.id, data);
    _output << "Изменения сохранены.\n";
}

void ConsoleUI::DeleteNote() {
    const auto id = ReadId();
    const auto& note = _service.GetNote(id);
    TextProcessor processor;
    const auto answer = processor.NormalizeLabel(ReadLine("Удалить «" + note.title + "»? Введите да: "));
    if (answer != "да") {
        _output << "Удаление отменено.\n";
        return;
    }
    _service.DeleteNote(id);
    _output << "Заметка удалена.\n";
}

void ConsoleUI::ShowResults(const std::vector<SearchResult>& iResults) const {
    if (iResults.empty()) {
        _output << "Подходящих заметок не найдено.\n";
        return;
    }
    _output << "Найдено заметок: " << iResults.size() << "\n";
    const auto flags = _output.flags();
    const auto precision = _output.precision();
    for (const auto& result : iResults) {
        const auto& note = _service.GetNote(result.noteId);
        _output << "[" << note.id << "] " << note.title << " | сходство: "
                  << std::fixed << std::setprecision(6) << result.score
                  << " | категория: " << note.category << "\n";
    }
    _output.flags(flags);
    _output.precision(precision);
}

void ConsoleUI::SearchNotes() const {
    const auto query = ReadLine("Поисковый запрос: ");
    TextProcessor processor;
    if (processor.Tokenize(query).empty()) {
        _output << "Введите хотя бы одно слово или число для поиска.\n";
        return;
    }
    ShowResults(_service.SearchNotes(query));
}

void ConsoleUI::FindSimilarNotes() const {
    ShowResults(_service.FindSimilarNotes(ReadId()));
}

void ConsoleUI::FilterNotes() const {
    const auto choice = TextProcessor::Trim(ReadLine("Фильтр: 1 — по категории, 2 — по тегу: "));
    if (choice != "1" && choice != "2") throw std::runtime_error("Выберите фильтр 1 или 2.");
    const auto label = TextProcessor::Trim(ReadLine(choice == "1" ? "Категория: " : "Тег: "));
    if (label.empty()) throw std::runtime_error("Значение фильтра не может быть пустым.");
    ShowList(choice == "1" ? _service.FilterByCategory(label) : _service.FilterByTag(label));
}

void ConsoleUI::Run() {
    while (true) {
        _output << "\n========== SMART NOTES ==========\n\n"
                     "1. Создать заметку\n2. Показать все заметки\n3. Просмотреть заметку\n"
                     "4. Редактировать заметку\n5. Удалить заметку\n6. Интеллектуальный поиск\n"
                     "7. Найти похожие заметки\n8. Фильтрация заметок\n0. Выход\n\n";
        try {
            const auto choice = TextProcessor::Trim(ReadLine("Выберите действие: "));
            if (choice == "0") { _output << "Работа завершена.\n"; return; }
            if (choice == "1") AddNote();
            else if (choice == "2") ShowList(_service.GetNotes());
            else if (choice == "3") ShowNote();
            else if (choice == "4") EditNote();
            else if (choice == "5") DeleteNote();
            else if (choice == "6") SearchNotes();
            else if (choice == "7") FindSimilarNotes();
            else if (choice == "8") FilterNotes();
            else _output << "Неверный пункт меню. Введите число от 0 до 8.\n";
        } catch (const InputEnded&) {
            _output << "\nВвод завершён. Незавершённое действие отменено.\n";
            return;
        } catch (const std::runtime_error& iError) {
            _output << "Ошибка: " << iError.what() << "\n";
            if (!_input) {
                _output << "Ввод недоступен. Работа завершена.\n";
                return;
            }
        }
    }
}
