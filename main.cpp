#include "ConsoleUI.hpp"
#include "FileNoteRepository.hpp"
#include "TfIdfSearchEngine.hpp"
#include <exception>
#include <memory>

int main() {
    ConsoleUI::ConfigureConsole();
    try {
        NoteService service(std::make_unique<FileNoteRepository>("data/notes.json"),
                            std::make_unique<TfIdfSearchEngine>());
        ConsoleUI ui(service);
        ui.Run();
        return 0;
    } catch (const std::runtime_error& iError) {
        std::cerr << "Ошибка: " << iError.what() << "\nЗапуск остановлен.\n";
    } catch (const std::exception&) {
        std::cerr << "Непредвиденный сбой приложения. Проверьте доступную память и доступ к файлам.\n";
    }
    return 1;
}
