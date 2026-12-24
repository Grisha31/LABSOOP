#pragma once
#include <cstdint>
#include <stdexcept>
#include <string>
#include <vector>

using Id = std::int64_t;

struct Student {
    Id id;
    std::string name;
};

struct Task {
    Id id;
    std::string title;
    std::string expected;
    std::string kind;
};

struct Result {
    Id submission_id;
    bool correct;
};

struct Submission {
    Id id;
    Id student_id;
    Id task_id;
    std::string answer;
    Result result;  
};

struct Stats {
    int total = 0;
    int correct = 0;
};


struct State {
    Id next_student = 1;
    Id next_task = 1;
    Id next_submission = 1;
    std::vector<Student> students;
    std::vector<Task> tasks;
    std::vector<Submission> submissions;
};

// Код HTTP выбирает сервер. Здесь описаны только причины ошибок.
struct Invalid : std::runtime_error { using std::runtime_error::runtime_error; };
struct Missing : std::runtime_error { using std::runtime_error::runtime_error; };
struct Conflict : std::runtime_error { using std::runtime_error::runtime_error; };