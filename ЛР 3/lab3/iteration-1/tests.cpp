#include "service.hpp"
#include <iostream>

void check(bool condition, const std::string& message) {
    if (!condition) throw std::runtime_error(message);
}

// 1. Создание, чтение, изменение и удаление без отправок.
void crud() {
    Service service;
    service.add_student("Иван");
    service.add_task("Столица", "Lyon", "exact");
    service.edit_student(1, "Анна");
    service.edit_task(1, "Столица Франции", "Paris", "exact");
    check(service.student(1).name == "Анна", "student update");
    check(service.task(1).expected == "Paris", "task update");
    service.remove_student(1);
    service.remove_task(1);
    check(service.state().students.empty() && service.state().tasks.empty(), "delete");
    check(service.add_student("Пётр").id == 2, "ID reuse");
}

// 2. Одинаковые ответы создают разные попытки.
void exact_and_repeats() {
    Service service;
    service.add_student("Анна");
    service.add_task("Язык", "C++", "exact");
    auto first = service.submit(1, 1, "C++");
    auto second = service.submit(1, 1, "C++");
    check(first.id != second.id && second.result.submission_id == second.id, "attempt IDs");
    check(first.result.correct && second.result.correct, "exact match");
    check(!service.submit(1, 1, "c++").result.correct, "case");
    check(!service.submit(1, 1, " C++").result.correct, "spaces");
}

// 3. Обе ссылки обязательны. Неверный запрос не расходует номер.
void references() {
    Service service;
    service.add_student("Анна");
    service.add_task("X", "A", "exact");
    try { service.submit(2, 1, "X"); check(false, "unknown student"); }
    catch (const Missing&) {}
    try { service.submit(1, 2, "X"); check(false, "unknown task"); }
    catch (const Missing&) {}
    check(service.submit(1, 1, "A").id == 1, "counter");
}

// 4. Даже неверная попытка блокирует удаление и замену эталона.
void locks() {
    Service service;
    service.add_student("Анна");
    service.add_task("X", "A", "exact");
    service.submit(1, 1, "B");
    try { service.remove_student(1); check(false, "student deleted"); }
    catch (const Conflict&) {}
    try { service.remove_task(1); check(false, "task deleted"); }
    catch (const Conflict&) {}
    try { service.edit_task(1, "X", "B", "exact"); check(false, "expected changed"); }
    catch (const Conflict&) {}
    service.edit_task(1, "Y", "A", "exact");
    check(service.task(1).title == "Y" && !service.submission(1).result.correct, "rename");
}

// 5. Два студента, два задания, три отправки.
void filters_and_stats() {
    Service service;
    service.add_student("Иван");
    service.add_student("Анна");
    service.add_task("X", "A", "exact");
    service.add_task("Y", "B", "exact");
    service.submit(1, 1, "A");
    service.submit(2, 1, "B");
    service.submit(1, 2, "B");
    check(service.attempts(1).size() == 2, "student filter");
    check(service.attempts(0, 1).size() == 2, "task filter");
    check(service.attempts(1, 2).at(0).id == 3 && service.attempts(2, 2).empty(), "both filters");
    check(service.stats(1).total == 2 && service.stats(1).correct == 1, "stats");
}

int main() {
    try {
        crud();
        std::cout << "PASS 1 - CRUD\n";
        exact_and_repeats();
        std::cout << "PASS 2 - exact and repeats\n";
        references();
        std::cout << "PASS 3 - references\n";
        locks();
        std::cout << "PASS 4 - locks\n";
        filters_and_stats();
        std::cout << "PASS 5 - filters and statistics\n";
    } catch (const std::exception& e) {
        std::cerr << "FAIL: " << e.what() << '\n';
        return 1;
    }
}
