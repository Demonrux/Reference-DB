#include "ConsoleApp.h"

#include <ftxui/component/component.hpp>
#include <ftxui/component/component_options.hpp>
#include <ftxui/component/screen_interactive.hpp>
#include <ftxui/dom/elements.hpp>

#include <exception>
#include <limits>
#include <sstream>
#include <stdexcept>
#include <utility>

namespace {
using namespace ftxui;

std::uint64_t parseNumber(const std::string& text,std::uint64_t minimum, std::uint64_t maximum) {
    if (text.empty() || text[0] == '-') {
        throw std::invalid_argument("Введите положительное целое число.");
    }

    std::size_t used = 0;
    const auto value = std::stoull(text, &used);

    if (used != text.size() || value < minimum || value > maximum) {
        throw std::invalid_argument("Число вне допустимого диапазона.");
    }

    return value;
}

std::string recordToString(const Record& record, const std::vector<Field>& fields) {
    std::ostringstream out;

    for (std::size_t i = 0; i < fields.size(); ++i) {
        if (i != 0) {
            out << " | ";
        }
        out << fields[i].name << " = " << record[i];
    }

    return out.str();
}
}

int ConsoleApp::showMenu(const std::string& title, const std::vector<std::string>& items) {
    using namespace ftxui;

    auto screen = ScreenInteractive::TerminalOutput();
    int selected = 0;
    std::optional<int> choice;

    MenuOption options;
    options.on_enter = [&] {
        choice = selected;
        screen.Exit();
    };

    auto menu = Menu(&items, &selected, options);

    auto renderer = Renderer(menu, [&] {
        return vbox({
                   text(title) | bold | color(Color::Cyan),
                   separator(),
                   menu->Render() | border,
                   text("Стрелки — выбор, Enter — открыть, q/Esc — назад") | dim
               }) | border;
    });

    auto app = CatchEvent(renderer, [&](Event event) {
        if (event == Event::Character('q') || event == Event::Escape) {
            screen.Exit();
            return true;
        }
        return false;
    });

    screen.Loop(app);
    return choice.value_or(-1);
}

std::optional<std::vector<std::string>> ConsoleApp::showForm(
    const std::string& title,
    const std::vector<std::string>& labels) {
    using namespace ftxui;

    auto screen = ScreenInteractive::TerminalOutput();
    std::vector<std::string> values(labels.size());
    std::vector<Component> inputs;
    inputs.reserve(labels.size());

    for (std::string& value : values) {
        inputs.push_back(Input(&value, "Введите значение"));
    }

    bool accepted = false;

    auto submit = Button("Ok", [&] {
        accepted = true;
        screen.Exit();
    });

    auto cancel = Button("Отмена", [&] {
        screen.Exit();
    });

    auto buttons = Container::Horizontal({submit, cancel});

    std::vector<Component> children = inputs;
    children.push_back(buttons);
    auto form = Container::Vertical(std::move(children));

    auto renderer = Renderer(form, [&] {
        Elements fields;

        for (std::size_t i = 0; i < labels.size(); ++i) {
            fields.push_back(vbox({ text(labels[i]),inputs[i]->Render() | border}));
        }

        fields.push_back(hbox({ submit->Render(),text("  "),cancel->Render()}));

        return vbox({
                   text(title) | bold | color(Color::Cyan),
                   separator(),
                   vbox(std::move(fields)),
                   text("Tab — переход между полями, Esc — отмена") | dim
               }) | border;
    });

    auto app = CatchEvent(renderer, [&](Event event) {
        if (event == Event::Escape) {
            screen.Exit();
            return true;
        }
        return false;
    });

    screen.Loop(app);

    if (!accepted) {
        return std::nullopt;
    }

    return values;
}

void ConsoleApp::showMessage(const std::string& title, const std::string& message) {
    using namespace ftxui;

    auto screen = ScreenInteractive::TerminalOutput();

    auto close = Button("OK", [&] {
        screen.Exit();
    });

    auto renderer = Renderer(close, [&] {
        return vbox({
                   text(title) | bold | color(Color::Cyan),
                   separator(),
                   text(message) | border,
                   close->Render()
               }) | border;
    });

    auto app = CatchEvent(renderer, [&](Event event) {
        if (event == Event::Escape || event == Event::Character('q')) {
            screen.Exit();
            return true;
        }
        return false;
    });

    screen.Loop(app);
}

int ConsoleApp::run() {
    while (true) {
        try {
            if (!table_) {
                const int choice = showMenu("Справочная база данных", {"Создать таблицу", "Открыть таблицу", "Выход"});

                if (choice == 0) {
                    createTable();
                } else if (choice == 1) {
                    openTable();
                } else {
                    return 0;
                }
            } else {
                const int choice = showMenu(
                    "Таблица открыта",
                    {"Показать записи",
                     "Добавить запись",
                     "Изменить поле",
                     "Удалить запись",
                     "Найти записи",
                     "Закрыть таблицу",
                     "Выход"});

                switch (choice) {
                case 0: showRecords(); break;
                case 1: addRecord(); break;
                case 2: editRecord(); break;
                case 3: deleteRecord(); break;
                case 4: searchRecords(); break;
                case 5: table_.reset(); break;
                default: return 0;
                }
            }
        } catch (const std::exception& error) {
            showMessage("Ошибка", error.what());
        }
    }
}

void ConsoleApp::createTable() {
    const auto pathForm = showForm("Создание таблицы", {"Имя файла, например books.rdb"});
    if (!pathForm) {
        return;
    }

    const std::string path = (*pathForm)[0];

    const auto countForm = showForm("Описание таблицы", {"Количество полей (от 1 до 64)"});
    if (!countForm) {
        return;
    }

    const auto count = parseNumber((*countForm)[0], 1, 64);
    std::vector<Field> fields;
    fields.reserve(static_cast<std::size_t>(count));

    for (std::uint64_t i = 0; i < count; ++i) {
        const auto nameForm = showForm("Поле " + std::to_string(i + 1), {"Название поля"});
        if (!nameForm) {
            return;
        }

        const int type = showMenu("Тип поля: " + (*nameForm)[0], {"Целое число", "Вещественное число", "Строка", "Отмена"});

        if (type < 0 || type == 3) {
            return;
        }

        Field field{
            (*nameForm)[0],
            static_cast<FieldType>(type + 1),
            0
        };

        if (field.type == FieldType::Text) {
            const auto widthForm = showForm("Максимальная длина", {"Длина строки в байтах (1-4096)"});
            if (!widthForm) {
                return;
            }

            field.width = static_cast<std::uint32_t>(parseNumber((*widthForm)[0], 1, 4096));
        }

        fields.push_back(std::move(field));
    }

    TableService::createFile(path, std::move(fields));
    table_ = std::make_unique<TableService>(path);
    showMessage("Готово", "Таблица создана и открыта.");
}

void ConsoleApp::openTable() {
    const auto form = showForm("Открытие таблицы", {"Путь к файлу таблицы"});
    if (!form) {
        return;
    }

    table_ = std::make_unique<TableService>((*form)[0]);
    showMessage("Готово", "Таблица открыта.");
}

void ConsoleApp::showRecords() {
    if (table_->rowCount() == 0) {
        showMessage("Записи", "Таблица пока пуста.");
        return;
    }

    std::ostringstream out;

    for (std::uint64_t i = 0; i < table_->rowCount(); ++i) {
        const auto record = table_->getRecord(i);

        out << i + 1 << ". ";
        if (record) {
            out << recordToString(*record, table_->fields());
        } else {
            out << "[удалена]";
        }
        out << '\n';
    }

    showMessage("Записи таблицы", out.str());
}

void ConsoleApp::addRecord() {
    std::vector<std::string> labels;
    for (const Field& field : table_->fields()) {
        labels.push_back(field.name);
    }

    const auto form = showForm("Новая запись", labels);
    if (!form) {
        return;
    }

    table_->addRecord(*form);
    showMessage("Готово", "Запись добавлена.");
}

void ConsoleApp::editRecord() {
    if (table_->rowCount() == 0) {
        showMessage("Изменение записи", "В таблице пока нет записей.");
        return;
    }

    const auto form = showForm(
        "Изменение записи",
        {"Номер записи", "Номер поля", "Новое значение"});
    if (!form) {
        return;
    }

    const auto row = parseNumber((*form)[0], 1, table_->rowCount()) - 1;
    const auto field = parseNumber((*form)[1], 1, table_->fields().size()) - 1;

    table_->updateField(row, static_cast<std::size_t>(field), (*form)[2]);

    showMessage("Готово", "Поле записи изменено.");
}

void ConsoleApp::deleteRecord() {
    if (table_->rowCount() == 0) {
        showMessage("Удаление записи", "В таблице пока нет записей.");
        return;
    }

    const auto form = showForm("Удаление записи", {"Номер записи"});
    if (!form) {
        return;
    }

    const auto row = parseNumber((*form)[0], 1, table_->rowCount()) - 1;

    table_->deleteRecord(row);
    showMessage("Готово", "Запись помечена как удалённая.");
}

void ConsoleApp::searchRecords() {
    std::vector<std::string> fieldNames;
    for (const Field& field : table_->fields()) {
        fieldNames.push_back(field.name);
    }

    const int field = showMenu("Выберите поле для поиска", fieldNames);
    if (field < 0) {
        return;
    }

    const auto form = showForm("Поиск", {"Искомое значение"});
    if (!form) {
        return;
    }

    const auto matches = table_->findRecursive(
        static_cast<std::size_t>(field), (*form)[0]);

    if (matches.empty()) {
        showMessage("Результат поиска", "Совпадений не найдено.");
        return;
    }

    std::ostringstream out;
    for (const auto index : matches) {
        const auto record = table_->getRecord(index);
        if (record) {
            out << index + 1 << ". "
                << recordToString(*record, table_->fields())
                << '\n';
        }
    }

    showMessage("Результаты поиска", out.str());
}
