#include "service.hpp"
#include "storage.hpp"
#include <boost/asio/ip/tcp.hpp>
#include <boost/beast/core.hpp>
#include <boost/beast/http.hpp>
#include <charconv>
#include <iostream>

namespace http = boost::beast::http;
using boost::asio::ip::tcp;
using std::string;

struct Reply {
    int code;
    json::value body;
    string allow = "";
};

Reply denied(const string& allowed) {
    return {405, json::object{{"error", "Method not allowed"}}, allowed};
}

// Запрещаем частичный разбор вроде "12abc".
Id number(const string& text) {
    Id id = 0;
    auto end = text.data() + text.size();
    auto result = std::from_chars(text.data(), end, id);
    if (result.ec != std::errc{} || result.ptr != end || id < 1)
        throw Invalid("Expected a positive integer");
    return id;
}

Id foreign_id(const json::value& v) {
    if (!v.is_int64() || v.as_int64() < 1) throw Invalid("Invalid ID");
    return v.as_int64();
}

string text(const json::value& v) {
    if (!v.is_string()) throw Invalid("Expected a string");
    return string(v.as_string());
}

string answer(const json::value& v) {
    if (v.is_number()) return json::serialize(v);
    return text(v);
}

json::object fields(const string& body, const std::vector<string>& required) {
    boost::system::error_code error;
    json::parse_options options;
    options.numbers = json::number_precision::precise;
    auto value = json::parse(body, error, {}, options);
    if (error || !value.is_object()) throw Invalid("Expected a JSON object");
    const auto& obj = value.as_object();
    for (const string& key : required) {
        if (!obj.contains(key)) throw Invalid("Missing field: " + key);
    }
    if (obj.size() != required.size()) throw Invalid("Unexpected field");
    return obj;
}

// Например, /submissions?student_id=1&task_id=2. Отсутствующий фильтр равен 0.
json::array history(const Service& service, string query, bool results_only) {
    Id student_id = 0;
    Id task_id = 0;
    while (!query.empty()) {
        auto sep = query.find('&');
        string part = query.substr(0, sep);
        if (part.starts_with("student_id=") && student_id == 0)
            student_id = number(part.substr(11));
        else if (part.starts_with("task_id=") && task_id == 0)
            task_id = number(part.substr(8));
        else
            throw Invalid("Unknown or duplicate filter");
        if (sep == string::npos) break;
        query = query.substr(sep + 1);
        if (query.empty()) throw Invalid("Empty filter");
    }

    json::array list;
    for (const auto& s : service.attempts(student_id, task_id)) {
        if (results_only) list.push_back(encode(s.result));
        else list.push_back(encode(s));
    }
    return list;
}

Reply route(Service& service, const string& method, const string& target, const string& body) {
    // Отделяем путь от фильтров, затем выделяем ресурс и ID.
    auto question = target.find('?');
    string path = target.substr(0, question);
    string query;
    if (question != string::npos) query = target.substr(question + 1);
    if (!query.empty() && (method != "GET" || (path != "/submissions" && path != "/results")))
        throw Invalid("Filters only apply to history lists");

    if (path == "/") {
        if (method != "GET") return denied("GET");
        return {200, json::object{{"resources", {"/students", "/tasks", "/submissions", "/results"}}}};
    }
    auto slash = path.find('/', 1);
    string resource = path.substr(0, slash);
    if (resource != "/students" && resource != "/tasks" &&
        resource != "/submissions" && resource != "/results") throw Missing("Unknown path");

    Id id = 0;
    if (slash != string::npos) {
        string tail = path.substr(slash + 1);
        auto extra = tail.find('/');
        id = number(tail.substr(0, extra));
        if (extra != string::npos) {
            if (resource != "/tasks" || tail.substr(extra) != "/stats") throw Missing("Unknown path");
            if (method != "GET") return denied("GET");
            Stats stats = service.stats(id);
            return {200, json::object{{"task_id", id}, {"total", stats.total}, {"correct", stats.correct}}};
        }
    }

    if (resource == "/students") {
        if (method == "GET" && !id) return {200, students_json(service.state())};
        if (method == "GET") return {200, encode(service.student(id))};
        if (method == "POST" && !id) {
            string name = text(fields(body, {"name"}).at("name"));
            return {201, encode(service.add_student(name))};
        }
        if (method == "PUT" && id) {
            string name = text(fields(body, {"name"}).at("name"));
            return {200, encode(service.edit_student(id, name))};
        }
        if (method == "DELETE" && id) {
            service.remove_student(id);
            return {204, nullptr};
        }
        return denied(id ? "GET, PUT, DELETE" : "GET, POST");
    }

    if (resource == "/tasks") {
        if (method == "GET" && !id) return {200, tasks_json(service.state())};
        if (method == "GET") return {200, encode(service.task(id))};
        if ((method == "POST" && !id) || (method == "PUT" && id)) {
            auto obj = fields(body, {"title", "expected", "kind"});
            string title = text(obj.at("title"));
            string expected = answer(obj.at("expected"));
            string kind = text(obj.at("kind"));
            if (id) return {200, encode(service.edit_task(id, title, expected, kind))};
            return {201, encode(service.add_task(title, expected, kind))};
        }
        if (method == "DELETE" && id) {
            service.remove_task(id);
            return {204, nullptr};
        }
        return denied(id ? "GET, PUT, DELETE" : "GET, POST");
    }

    // Отправки и результаты доступны только для создания попытки и чтения.
    if (resource == "/submissions" && method == "POST" && !id) {
        auto obj = fields(body, {"student_id", "task_id", "answer"});
        Id student_id = foreign_id(obj.at("student_id"));
        Id task_id = foreign_id(obj.at("task_id"));
        return {201, encode(service.submit(student_id, task_id, answer(obj.at("answer"))))};
    }
    if (method != "GET") return denied(resource == "/submissions" && !id ? "GET, POST" : "GET");
    if (!id) return {200, history(service, query, resource == "/results")};
    const auto& s = service.submission(id);
    if (resource == "/results") return {200, encode(s.result)};
    return {200, encode(s)};
}

Reply handle(Service& service, const Storage& storage, const http::request<http::string_body>& request) {
    try {
        string method(request.method_string());
        Reply reply = route(service, method, string(request.target()), request.body());
        // Сначала сохраняем изменения, только потом подтверждаем их клиенту.
        if (method != "GET" && reply.code < 300) storage.save(service.state());
        return reply;
    } catch (const Invalid& e) {
        return {400, json::object{{"error", e.what()}}};
    } catch (const Missing& e) {
        return {404, json::object{{"error", e.what()}}};
    } catch (const Conflict& e) {
        return {409, json::object{{"error", e.what()}}};
    } catch (const std::exception& e) {
        std::cerr << e.what() << '\n';
        // Если запись не удалась, возвращаемся к последнему сохранённому состоянию.
        service = Service(storage.load());
        return {500, json::object{{"error", "Internal server error"}}};
    }
}

// Один клиент — один запрос и один ответ.
void serve(tcp::socket socket, Service& service, const Storage& storage) {
    boost::beast::flat_buffer buffer;
    http::request_parser<http::string_body> parser;
    parser.body_limit(65536);
    boost::system::error_code error;
    http::read(socket, buffer, parser, error);
    if (error == http::error::end_of_stream) return;

    Reply reply;
    if (error == http::error::body_limit) reply = {413, json::object{{"error", "Body too large"}}};
    else if (error) reply = {400, json::object{{"error", "Malformed HTTP request"}}};
    else reply = handle(service, storage, parser.get());

    http::response<http::string_body> response{static_cast<http::status>(reply.code), 11};
    response.keep_alive(false);
    if (!reply.allow.empty()) response.set(http::field::allow, reply.allow);
    if (reply.code != 204) {
        response.set(http::field::content_type, "application/json; charset=utf-8");
        response.body() = json::serialize(reply.body);
        response.prepare_payload();
    }
    http::write(socket, response, error);
    socket.shutdown(tcp::socket::shutdown_send, error);
}

int main(int argc, char** argv) {
    try {
        if (argc > 3) throw Invalid("Usage: checker [port] [data.json]");
        string port_text = argc > 1 ? argv[1] : "8080";
        Id port = port_text == "0" ? 0 : number(port_text);
        if (port > 65535) throw Invalid("Invalid port");
        Storage storage(argc > 2 ? argv[2] : "data.json");
        Service service(storage.load());
        boost::asio::io_context context;
        auto address = boost::asio::ip::address_v4::loopback();
        tcp::acceptor listener(context, {address, static_cast<unsigned short>(port)});
        std::cout << "http://127.0.0.1:" << listener.local_endpoint().port() << std::endl;
        for (;;) serve(listener.accept(), service, storage);
    } catch (const std::exception& e) {
        std::cerr << "Server error: " << e.what() << '\n';
        return 1;
    }
}