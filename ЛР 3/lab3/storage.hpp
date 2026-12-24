#pragma once
#include "models.hpp"
#include <boost/json.hpp>
#include <filesystem>
#include <fstream>

namespace json = boost::json;

// Один формат объектов для файла и ответов HTTP.
inline json::object encode(const Student& s) {
    return {{"id", s.id}, {"name", s.name}};
}

inline json::object encode(const Task& t) {
    return {{"id", t.id}, {"title", t.title}, {"expected", t.expected}, {"kind", t.kind}};
}

inline json::object encode(const Result& r) {
    return {{"submission_id", r.submission_id}, {"correct", r.correct}};
}

inline json::object encode(const Submission& s) {
    return {{"id", s.id}, {"student_id", s.student_id}, {"task_id", s.task_id},
            {"answer", s.answer}, {"result", encode(s.result)}};
}

inline json::array students_json(const State& data) {
    json::array list;
    for (const auto& s : data.students) list.push_back(encode(s));
    return list;
}

inline json::array tasks_json(const State& data) {
    json::array list;
    for (const auto& t : data.tasks) list.push_back(encode(t));
    return list;
}

class Storage {
    std::filesystem::path file;

    // Обе версии записывают объекты по возрастанию ID, с возможными пропусками.
    static Id read_id(const json::value& item, Id& previous, Id next) {
        Id id = item.at("id").as_int64();
        if (id <= previous || id >= next) throw Invalid("Invalid ID sequence in file");
        previous = id;
        return id;
    }

public:
    explicit Storage(const std::string& path) : file(path) {}

    State load() const {
        State data;
        if (!std::filesystem::exists(file)) return data;
        std::ifstream input(file, std::ios::binary);
        if (!input) throw std::runtime_error("Cannot open storage");
        auto root = json::parse(input);
        if (root.at("version").as_int64() != 1) throw Invalid("Unknown file version");

        data.next_student = root.at("next_student").as_int64();
        data.next_task = root.at("next_task").as_int64();
        data.next_submission = root.at("next_submission").as_int64();
        if (data.next_student < 1 || data.next_task < 1 || data.next_submission < 1)
            throw Invalid("Invalid ID counter");

        Id previous = 0;
        for (const auto& v : root.at("students").as_array()) {
            Id id = read_id(v, previous, data.next_student);
            data.students.push_back({id, std::string(v.at("name").as_string())});
        }
        previous = 0;
        for (const auto& v : root.at("tasks").as_array()) {
            Id id = read_id(v, previous, data.next_task);
            data.tasks.push_back({id, std::string(v.at("title").as_string()),
                std::string(v.at("expected").as_string()), std::string(v.at("kind").as_string())});
        }
        previous = 0;
        for (const auto& v : root.at("submissions").as_array()) {
            Id id = read_id(v, previous, data.next_submission);
            const auto& r = v.at("result");
            Result result{r.at("submission_id").as_int64(), r.at("correct").as_bool()};
            data.submissions.push_back({id, v.at("student_id").as_int64(),
                v.at("task_id").as_int64(), std::string(v.at("answer").as_string()), result});
        }
        return data;
    }

    void save(const State& data) const {
        json::array attempts;
        for (const auto& s : data.submissions) attempts.push_back(encode(s));
        json::object root{
            {"version", 1}, {"next_student", data.next_student}, {"next_task", data.next_task},
            {"next_submission", data.next_submission}, {"students", students_json(data)},
            {"tasks", tasks_json(data)}, {"submissions", attempts}
        };

        // Заменяем основной файл только после успешной записи и закрытия временного.
        auto temp = file;
        temp += ".tmp";
        std::ofstream output;
        output.exceptions(std::ios::failbit | std::ios::badbit);
        output.open(temp, std::ios::binary | std::ios::trunc);
        output << json::serialize(root);
        output.close();
        std::filesystem::rename(temp, file);
    }
};
