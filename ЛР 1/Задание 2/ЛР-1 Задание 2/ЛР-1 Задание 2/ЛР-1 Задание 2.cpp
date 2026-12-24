#include <iostream>
#include <string>
#include <vector>
#include <memory>
#include <algorithm>
#include <locale>
#include <sstream>

using namespace std;

//Дерево корень дети
template<class T>
class Tree {
    struct Node {
        int id, parent;
        T data;
        vector<unique_ptr<Node>> children;

        Node(int id, int parent, const T& data)
            : id(id), parent(parent), data(data) {}
    };

    unique_ptr<Node> root;
    int nextId = 2;

    //Возвращаемый указатель не владеет узлом
    Node* findNode(Node* node, int id) const {
        if (node->id == id) return node;
        for (const auto& child : node->children)
            if (Node* found = findNode(child.get(), id)) return found;
        return nullptr;
    }

public:
    explicit Tree(const T& data) : root(make_unique<Node>(1, 0, data)) {}
    Tree(const Tree&) = delete;
    Tree& operator=(const Tree&) = delete;

    //1 — корень, 0 — нет узла или ошибка добавления
    int add(int parentId, const T& data) {
        Node* parent = findNode(root.get(), parentId);
        if (!parent) return 0;
        parent->children.push_back(make_unique<Node>(nextId, parentId, data));
        return nextId++;
    }

    const T* get(int id) const {
        Node* node = findNode(root.get(), id);
        return node ? &node->data : nullptr;
    }

    int parent(int id) const {
        Node* node = findNode(root.get(), id);
        return node ? node->parent : 0;
    }

    vector<int> children(int id) const {
        vector<int> result;
        Node* node = findNode(root.get(), id);
        if (node)
            for (const auto& child : node->children)
                result.push_back(child->id);
        return result;
    }

    //Удалять можно только листья, кроме корня
    bool remove(int id) {
        Node* node = findNode(root.get(), id);
        if (!node || id == 1 || !node->children.empty()) return false;
        Node* parent = findNode(root.get(), node->parent);
        auto& list = parent->children;
        for (auto it = list.begin(); it != list.end(); ++it)
            if ((*it)->id == id) {
                list.erase(it);
                return true;
            }
        return false;
    }
};

//Общие алгоритмы: не знают о документах и внутреннем устройстве узлов
template<class T, class Action>
void traverse(const Tree<T>& tree, int id, Action action, int depth = 0) {
    if (!tree.get(id)) return;
    action(id, depth);
    for (int child : tree.children(id))
        traverse(tree, child, action, depth + 1);
}

template<class T>
vector<int> descendants(const Tree<T>& tree, int id) {
    vector<int> result;
    traverse(tree, id, [&](int current, int depth) {
        if (depth > 0) result.push_back(current);
        });
    return result;
}

template<class T>
vector<int> pathTo(const Tree<T>& tree, int id) {
    vector<int> result;
    if (!tree.get(id)) return result;
    for (; id != 0; id = tree.parent(id)) result.push_back(id);
    reverse(result.begin(), result.end());
    return result;
}

//Узел считается своим собственным предком
template<class T>
int commonAncestor(const Tree<T>& tree, int first, int second) {
    auto a = pathTo(tree, first);
    auto b = pathTo(tree, second);
    int result = 0;
    for (size_t i = 0; i < min(a.size(), b.size()) && a[i] == b[i]; ++i)
        result = a[i];
    return result;
}


//Идентификатор версии — идентификатор ее узла в дереве
struct Version {
    string text;
};

class History {
    Tree<Version> tree;

public:
    explicit History(const string& text) : tree(Version{ text }) {}

    //parentId задает версию, от которой продолжается работа
    int add(int parentId, const string& text) {
        return tree.add(parentId, Version{ text });
    }
    const Version* find(int id) const { return tree.get(id); }
    vector<int> children(int id) const { return tree.children(id); }
    vector<int> descendants(int id) const { return ::descendants(tree, id); }
    vector<int> path(int id) const { return pathTo(tree, id); }
    int ancestor(int a, int b) const { return commonAncestor(tree, a, b); }
    bool remove(int id) { return tree.remove(id); }

    template<class Action>
    void walk(Action action) const { traverse(tree, 1, action); }
};

//Вывод отделен от хранения и алгоритмов
void printHistory(const History& history, ostream& out) {
    history.walk([&](int id, int depth) {
        out << string(depth * 4, ' ') << id << ": "
            << history.find(id)->text << '\n';
        });
}

void printIds(const string& title, const vector<int>& ids) {
    cout << title;
    for (int id : ids) cout << id << ' ';
    cout << '\n';
}

//Тесты выполняются и в Debug, и в Release
void check(bool condition) {
    if (!condition) {
        cerr << "Ошибка теста!\n";
        exit(EXIT_FAILURE);
    }
}

int main() {
    setlocale(LC_ALL, "Russian");

    History history("Начальный документ");                   // 1
    check(history.find(1)->text == "Начальный документ");
    check(history.children(1).empty());
    check(history.descendants(1).empty());
    check(history.path(1) == vector<int>{1});
    check(!history.remove(1));

    int a = history.add(1, "Документ: введение");             // 2
    int b = history.add(1, "Документ: альтернативное введение"); // 3
    int c = history.add(a, "Документ: введение и глава 1");   // 4
    int d = history.add(a, "Документ: введение и план");      // 5
    int e = history.add(c, "Документ: введение и главы 1, 2");// 6
    int f = history.add(b, "Документ: альтернативный вариант");// 7


    check(a == 2 && b == 3 && c == 4 && d == 5 && e == 6 && f == 7);
    check(history.find(c)->text == "Документ: введение и глава 1");
    check(history.children(1) == vector<int>({ a, b }));
    check(history.children(a) == vector<int>({ c, d }));
    check(history.descendants(a) == vector<int>({ c, e, d }));
    check(history.descendants(e).empty());
    check(history.path(e) == vector<int>({ 1, a, c, e }));
    check(history.ancestor(e, d) == a);
    check(history.ancestor(e, f) == 1);
    check(history.ancestor(a, e) == a);
    check(history.ancestor(e, e) == e);

    vector<int> order, depths;
    history.walk([&](int id, int depth) {
        order.push_back(id);
        depths.push_back(depth);
        });
    check(order == vector<int>({ 1, a, c, e, d, b, f }));
    check(depths == vector<int>({ 0, 1, 2, 3, 2, 1, 2 }));

    ostringstream output;
    printHistory(history, output);
    check(output.str() ==
        "1: Начальный документ\n"
        "    2: Документ: введение\n"
        "        4: Документ: введение и глава 1\n"
        "            6: Документ: введение и главы 1, 2\n"
        "        5: Документ: введение и план\n"
        "    3: Документ: альтернативное введение\n"
        "        7: Документ: альтернативный вариант\n");

    //Несуществующая версия и запрещенное удаление
    check(history.find(99) == nullptr);
    check(history.add(99, "Ошибка") == 0);
    check(history.children(99).empty());
    check(history.descendants(99).empty());
    check(history.path(99).empty());
    check(history.ancestor(e, 99) == 0);
    check(history.ancestor(99, e) == 0);
    check(!history.remove(99) && !history.remove(a));
    check(history.children(a) == vector<int>({ c, d }));

    cout << "История версий:\n";
    printHistory(history, cout);
    cout << "\nНайдена версия " << c << ": " << history.find(c)->text << '\n';
    printIds("Дети версии 2: ", history.children(a));
    printIds("Все потомки версии 2: ", history.descendants(a));
    printIds("Путь к версии 6: ", history.path(e));
    cout << "Общий предок 6 и 5: " << history.ancestor(e, d) << '\n';
    cout << "Общий предок 6 и 7: " << history.ancestor(e, f) << '\n';

    check(history.remove(e));
    check(history.find(e) == nullptr && !history.remove(e));
    check(history.children(c).empty());
    check(history.path(e).empty());
    check(history.descendants(a) == vector<int>({ c, d }));
    check(history.remove(c));
    check(history.children(a) == vector<int>{d});
    int newId = history.add(a, "Документ: новая ветвь");
    check(newId == 8); //Удаленные идентификаторы не используются повторно
    check(history.path(newId) == vector<int>({ 1, a, newId }));
    check(history.children(b) == vector<int>{f});

    cout << "\nПосле удаления версий 6, 4 и добавления версии 8:\n";
    printHistory(history, cout);

    //То же дерево и алгоритмы работают с другим типом данных
    Tree<int> numbers(10);
    int child = numbers.add(1, 20);
    check(*numbers.get(child) == 20 && numbers.parent(child) == 1);
    check(numbers.parent(1) == 0 && numbers.parent(99) == 0);
    check(pathTo(numbers, child) == vector<int>({ 1, child }));
    check(descendants(numbers, 1) == vector<int>{child});
    check(commonAncestor(numbers, 1, child) == 1);
    check(numbers.remove(child) && !numbers.remove(1));

    cout << "\nВсе тесты пройдены.\n";

    History abc("хэй");
    int a1 = abc.add(1, "итс ми");
    int b1 = abc.add(a1, "итс верити");
    cout << "Дерево примера: \n";
    History abc1("аск ми энифинг");
    printHistory(abc, cout);
    printHistory(abc1, cout);
    printIds("Дети верити: ", abc.descendants(1));


}
