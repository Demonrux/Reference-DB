#pragma once

#include "TableService.h"

#include <memory>
#include <optional>
#include <string>
#include <vector>

class ConsoleApp {
public:
    int run();

private:
    std::unique_ptr<TableService> table_;

    int showMenu(const std::string& title, const std::vector<std::string>& items);

    std::optional<std::vector<std::string>> showForm(const std::string& title, const std::vector<std::string>& labels);

    void showMessage(const std::string& title, const std::string& message);
    void createTable();
    void openTable();
    void showRecords();
    void addRecord();
    void editRecord();
    void deleteRecord();
    void searchRecords();
};
