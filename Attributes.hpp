#pragma once
#include <cstdint>
#include <ostream>
#include <string>

class Price {
private:
    std::int64_t kopecks_ = 0;

    explicit Price(std::int64_t kopecks);

public:
    Price() = default;

    static Price fromKopecks(std::int64_t kopecks);
    static Price fromRubles(std::int64_t rubles);
    static Price fromRublesAndKopecks(std::int64_t rubles, std::int64_t kopecks);
    static Price parseRubles(const std::string& text);

    std::int64_t getKopecks() const noexcept;
    void setKopecks(std::int64_t newKopecks);

    Price operator+(const Price& other) const;
    Price operator-(const Price& other) const;
    Price multiply(int factor) const;
    Price percentHalfUp(int percent) const;

    bool operator==(const Price& other) const noexcept;
    bool operator!=(const Price& other) const noexcept;
    bool operator<(const Price& other) const noexcept;
    bool operator<=(const Price& other) const noexcept;
    bool operator>(const Price& other) const noexcept;
    bool operator>=(const Price& other) const noexcept;

    std::string toString() const;
};

std::ostream& operator<<(std::ostream& os, const Price& price);

class Quantity {
private:
    int value_ = 0;

public:
    explicit Quantity(int val);

    int getValue() const noexcept;
    void setValue(int newVal);
    void change(int delta);
};

class Weight {
private:
    double valueKg_ = 0.0;

public:
    Weight() = default;
    explicit Weight(double valKg);

    double getValue() const noexcept;
    void setValue(double newValKg);
    std::int64_t toGramsRounded() const noexcept;

    Weight operator+(const Weight& other) const;
    Weight multiply(int factor) const;
};
