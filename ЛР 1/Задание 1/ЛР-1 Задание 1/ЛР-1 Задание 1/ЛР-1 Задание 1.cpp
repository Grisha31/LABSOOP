#include <iostream>
#include <cmath>
#include <string>
#include <locale>

using namespace std;

//1) Иммутабельный класс комплексного числа
class Complex {
private:
    const double re;
    const double im;

public:
    Complex(double r = 0.0, double i = 0.0) : re(r), im(i) {}

    double getRe() const {
        return re;
    }
    double getIm() const {
        return im;
    }

    Complex operator+(const Complex& other) const {
        return Complex(re + other.re, im + other.im);
    }
    Complex operator-(const Complex& other) const {
        return Complex(re - other.re, im - other.im);
    }
    Complex operator*(const Complex& other) const {
        return Complex(re * other.re - im * other.im, re * other.im + im * other.re);
    }
    Complex operator/(const Complex& other) const {
        double znam = other.re * other.re + other.im * other.im;
        return Complex((re * other.re + im * other.im) / znam, (im * other.re - re * other.im) / znam);
    }

    bool operator==(const Complex& other) const {
        return re == other.re && im == other.im;
    }

    double abs() const {
        return std::sqrt(re * re + im * im);
    }

    Complex sqrt() const {
        double r = abs();
        double phi = std::atan2(im, re);
        return Complex(std::sqrt(r) * std::cos(phi / 2.0), std::sqrt(r) * std::sin(phi / 2.0));
    }

    friend ostream& operator<<(ostream& os, const Complex& c) {
        os << c.re << (c.im >= 0 ? "+" : "") << c.im << "i";
        return os;
    }
};

//Структура для возврата корней
struct Roots {
    Complex r1;
    Complex r2;
    int count;
};

//2) Абстрактный класс Уравнения
class Base {
public:
    virtual ~Base() = default;
    virtual Complex operator()(const Complex& x) const = 0;
    virtual Roots solve() const = 0;
    virtual void print() const = 0;
};


//3) Линейное уравнение
class Linear : public Base {
private:
    Complex a, b;

public:
    Linear(const Complex& a, const Complex& b) : a(a), b(b) {
        if (a == Complex(0, 0)) throw "Ошибка: a не может быть 0.";
    }

    Complex operator()(const Complex& x) const override {
        return a * x + b;
    }
    Roots solve() const override {
        return { (Complex(0,0) - b) / a, Complex(), 1 };
    }

    void print() const override {
        cout << "Линейное: (" << a << ")x + (" << b << ") = 0";
    }
};

//4) Квадратное уравнение
class Quadratic : public Base {
private:
    Complex a, b, c;

public:
    Quadratic(const Complex& a, const Complex& b, const Complex& c) : a(a), b(b), c(c) {
        if (a == Complex(0, 0)) throw "Ошибка: коэффициент 'a' не может быть 0.";
    }

    Complex operator()(const Complex& x) const override {
        return a * x * x + b * x + c;
    }

    Roots solve() const override {
        Complex D = b * b - Complex(4, 0) * a * c;
        Complex sqrtD = D.sqrt();
        Complex twoA = Complex(2, 0) * a;
        return {
            (Complex(0,0) - b + sqrtD) / twoA, (Complex(0,0) - b - sqrtD) / twoA, 2
        };
    }

    void print() const override {
        cout << "Квадратное: (" << a << ")x^2 + (" << b << ")x + (" << c << ") = 0";
    }
};


//5) Коллекция уравнений
class DataBase {
private:
    static const int MAX_COUNT = 100;
    Base* data[MAX_COUNT];
    int count;

public:
    DataBase() : count(0) {}

    ~DataBase() {
        for (int i = 0; i < count; ++i) {
            delete data[i];
        }
    }

    DataBase(const DataBase&) = delete;
    DataBase& operator=(const DataBase&) = delete;

    void add(Base* a) {
        if (count >= MAX_COUNT) {
            cout << "Коллекция переполнена!\n";
            delete a;
            return;
        }
        data[count++] = a;
    }

    void print() const {
        if (count == 0) {
            cout << "Коллекция пуста.\n";
            return;
        }
        for (int i = 0; i < count; ++i) {
            cout << "ID " << i + 1 << " | ";
            data[i]->print();
            cout << "\n";
        }
    }

    void solve() const {
        for (int i = 0; i < count; ++i) {
            cout << "Корни уравнения #" << i + 1 << ": ";
            Roots res = data[i]->solve();
            cout << res.r1 << " ";
            if (res.count == 2) {
                cout << res.r2;
            }
            cout << "\n";
        }
    }

    void SolveInPosition(const Complex& x) const {
        for (int i = 0; i < count; ++i) {
            cout << "f" << i + 1 << "(" << x << ") = " << (*data[i])(x) << "\n";
        }
    }

    void find(const Complex& x) const {
        bool found = false;
        for (int i = 0; i < count; ++i) {
            if ((*data[i])(x).abs() < 1e-9) {
                cout << "Уравнение ID " << i + 1 << " имеет корень " << x << "\n";
                found = true;
            }
        }
        if (!found) cout << "Уравнений с корнем " << x << " не найдено.\n";
    }
};

Complex inputComplex(const string& name) {
    double r, i;
    cout << "Введите " << name << " (действ. и мнимую через пробел): ";
    cin >> r >> i;
    return Complex(r, i);
}

int main() {
    setlocale(LC_ALL, "Russian");
    DataBase data;
    int a;

    while (true) {
        cout << "\nМеню\n";
        cout << "1. Добавить линейное уравнение\n";
        cout << "2. Добавить квадратное уравнение\n";
        cout << "3. Вывести все уравнения\n";
        cout << "4. Решить все уравнения\n";
        cout << "5. Вычислить в точке\n";
        cout << "6. Найти уравнение с корнем\n";
        cout << "0. Выход\n";
        cout << "Выбор: ";

        cin >> a;

        try {
            if (a == 1) {
                Complex a = inputComplex("a");
                Complex b = inputComplex("b");
                data.add(new Linear(a, b));
                cout << "Добавлено.\n";
            }
            else if (a == 2) {
                Complex a = inputComplex("a");
                Complex b = inputComplex("b");
                Complex c = inputComplex("c");
                data.add(new Quadratic(a, b, c));
                cout << "Добавлено.\n";
            }
            else if (a == 3) data.print();
            else if (a == 4) data.solve();
            else if (a == 5) data.SolveInPosition(inputComplex("x"));
            else if (a == 6) data.find(inputComplex("корень"));
            else if (a == 0) break;
            else cout << "Неверный ввод.\n";
        }
        catch (const char* msg) {
            cout << msg << "\n";
        }
    }
    return 0;
}