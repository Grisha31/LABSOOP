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

// 6. Пробелы только по краям, регистр только у латинских букв.
void ascii_rules() {
    Service service;
    service.add_student("Иван");
    service.add_task("X", "  Hello Мир ", "ascii");
    check(service.submit(1, 1, "hELLo Мир  ").result.correct, "ASCII case");
    check(service.submission(1).answer == "hELLo Мир  ", "original answer");
    for (auto s : {"hello мир", "Hello  Мир", "\tHello Мир", "Hello Мир\n"})
        check(!service.submit(1, 1, s).result.correct, s);
    service.add_task("Empty", "", "ascii");
    check(service.submit(1, 2, "   ").result.correct, "blank");
}

// 7. Разница ровно 0,01 допустима. Неверная запись сохраняется как ошибка студента.
void numbers() {
    Service service;
    service.add_student("Иван");
    service.add_task("X", "1.00", "exact");
    service.edit_task(1, "X", "1.00", "numeric");
    for (auto s : {"1", "1.01", "0.99", "99e-2", "+1.001", "0.99000000000000000001"})
        check(service.submit(1, 1, s).result.correct, s);
    for (auto s : {"1.01000000000000000001", "0.98999999999999999", "1.011", "-1"})
        check(!service.submit(1, 1, s).result.correct, s);
    try { service.edit_task(1, "X", "1.00", "ascii"); check(false, "kind changed"); }
    catch (const Conflict&) {}
    service.add_task("Zero", "0", "numeric");
    for (auto bad : {"NaN", "inf", "", "0x0", "0,0", "1e9999", "+-0", "0 1"}) {
        try { service.add_task("Bad", bad, "numeric"); check(false, "bad reference"); }
        catch (const Invalid&) {}
        check(!service.submit(1, 2, bad).result.correct, "bad student answer");
    }
    check(service.stats(2).total == 8 && service.stats(2).correct == 0, "invalid attempts");
    service.add_task("Large", "10000000000000000", "numeric");
    check(!service.submit(1, 3, "10000000000000000.02").result.correct, "large");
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
        ascii_rules();
        std::cout << "PASS 6 - ASCII comparison\n";
        numbers();
        std::cout << "PASS 7 - numeric comparison\n";
    } catch (const std::exception& e) {
        std::cerr << "FAIL: " << e.what() << '\n';
        return 1;
    }
}
