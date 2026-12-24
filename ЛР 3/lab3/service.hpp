#pragma once
#include "models.hpp"
#include "checker.hpp"
#include <limits>

class Service {
    State data;

    static Id new_id(Id& next) {
        if (next == std::numeric_limits<Id>::max()) throw Conflict("No available IDs");
        return next++;
    }

    static void check_name(const std::string& name) {
        if (name.size() > 512 || name.find_first_not_of(" \t\r\n\v\f") == std::string::npos)
            throw Invalid("Name or title must be nonblank and at most 512 bytes");
    }

    static void check_length(const std::string& answer) {
        if (answer.size() > 4096) throw Invalid("Answer exceeds 4096 bytes");
    }

    static void check_task(const Task& task) {
        check_name(task.title);
        check_length(task.expected);
        checker_for(task.kind).validate(task.expected);
    }

    bool has_submissions(Id task_id) const {
        for (const auto& s : data.submissions) {
            if (s.task_id == task_id) return true;
        }
        return false;
    }

public:
    Service() = default;

    explicit Service(State saved) : data(std::move(saved)) {
        for (const auto& s : data.students) check_name(s.name);
        for (const auto& t : data.tasks) check_task(t);
        for (const auto& s : data.submissions) {
            student(s.student_id);
            task(s.task_id);
            check_length(s.answer);
            if (s.id != s.result.submission_id) throw Invalid("Invalid result ID");
        }
    }

    const State& state() const { return data; }

    // Студенты
    const Student& student(Id id) const {
        for (const auto& s : data.students) {
            if (s.id == id) return s;
        }
        throw Missing("Student not found");
    }

    Student add_student(const std::string& name) {
        check_name(name);
        Student s{new_id(data.next_student), name};
        data.students.push_back(s);
        return s;
    }

    Student edit_student(Id id, const std::string& name) {
        check_name(name);
        for (auto& s : data.students) {
            if (s.id == id) {
                s.name = name;
                return s;
            }
        }
        throw Missing("Student not found");
    }

    void remove_student(Id id) {
        for (const auto& s : data.submissions) {
            if (s.student_id == id) throw Conflict("Student has submissions");
        }
        for (auto it = data.students.begin(); it != data.students.end(); ++it) {
            if (it->id == id) {
                data.students.erase(it);
                return;
            }
        }
        throw Missing("Student not found");
    }

    // Задания
    const Task& task(Id id) const {
        for (const auto& t : data.tasks) {
            if (t.id == id) return t;
        }
        throw Missing("Task not found");
    }

    Task add_task(const std::string& title, const std::string& expected, const std::string& kind) {
        Task t{0, title, expected, kind};
        check_task(t);
        t.id = new_id(data.next_task);
        data.tasks.push_back(t);
        return t;
    }

    Task edit_task(Id id, const std::string& title, const std::string& expected, const std::string& kind) {
        for (auto& t : data.tasks) {
            if (t.id != id) continue;
            // После первой попытки разрешено менять только название.
            if ((t.expected != expected || t.kind != kind) && has_submissions(id))
                throw Conflict("Expected answer and kind are locked");
            Task updated{id, title, expected, kind};
            check_task(updated);
            t = updated;
            return t;
        }
        throw Missing("Task not found");
    }

    void remove_task(Id id) {
        if (has_submissions(id)) throw Conflict("Task has submissions");
        for (auto it = data.tasks.begin(); it != data.tasks.end(); ++it) {
            if (it->id == id) {
                data.tasks.erase(it);
                return;
            }
        }
        throw Missing("Task not found");
    }


    Submission submit(Id student_id, Id task_id, const std::string& answer) {
        student(student_id);
        const Task& t = task(task_id);
        check_length(answer);
        const Checker& checker = checker_for(t.kind);
        bool correct = checker.check(t.expected, answer);

        Id id = new_id(data.next_submission);
        Result result{id, correct};
        Submission s{id, student_id, task_id, answer, result};
        data.submissions.push_back(s);
        return s;
    }

    const Submission& submission(Id id) const {
        for (const auto& s : data.submissions) {
            if (s.id == id) return s;
        }
        throw Missing("Submission not found");
    }

    //0 означает, что соответствующий фильтр не задан
    std::vector<Submission> attempts(Id student_id = 0, Id task_id = 0) const {
        if (student_id != 0) student(student_id);
        if (task_id != 0) task(task_id);
        std::vector<Submission> found;
        for (const auto& s : data.submissions) {
            if (student_id != 0 && s.student_id != student_id) continue;
            if (task_id != 0 && s.task_id != task_id) continue;
            found.push_back(s);
        }
        return found;
    }

    Stats stats(Id task_id) const {
        task(task_id);
        Stats counts;
        for (const auto& s : data.submissions) {
            if (s.task_id == task_id) {
                ++counts.total;
                if (s.result.correct) ++counts.correct;
            }
        }
        return counts;
    }
};