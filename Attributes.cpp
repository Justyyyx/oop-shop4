#include "Attributes.hpp"
#include <cctype>
#include <cmath>
#include <iomanip>
#include <sstream>
#include <stdexcept>

Price::Price(std::int64_t kopecks) {
    setKopecks(kopecks);
}

Price Price::fromKopecks(std::int64_t kopecks) {
    return Price(kopecks);
}

Price Price::fromRubles(std::int64_t rubles) {
    if (rubles < 0) {
        throw std::invalid_argument("Price in rubles cannot be negative");
    }
    return Price(rubles * 100);
}

Price Price::fromRublesAndKopecks(std::int64_t rubles, std::int64_t kopecks) {
    if (rubles < 0 || kopecks < 0 || kopecks >= 100) {
        throw std::invalid_argument("Invalid rubles/kopecks values");
    }
    return Price(rubles * 100 + kopecks);
}

Price Price::parseRubles(const std::string& text) {
    if (text.empty()) {
        throw std::invalid_argument("Price string cannot be empty");
    }
    if (text[0] == '-' || text[0] == '+') {
        throw std::invalid_argument("Price must be a non-negative number without sign");
    }

    const size_t dotPos = text.find('.');
    if (dotPos != std::string::npos && text.find('.', dotPos + 1) != std::string::npos) {
        throw std::invalid_argument("Invalid price format: multiple decimal points");
    }

    const std::string rubPart = (dotPos == std::string::npos) ? text : text.substr(0, dotPos);
    const std::string kopPart = (dotPos == std::string::npos) ? "" : text.substr(dotPos + 1);

    if (rubPart.empty() || kopPart.size() > 2) {
        throw std::invalid_argument("Price must be in format R or R.KK (e.g. 1000.00)");
    }
    for (unsigned char c : rubPart) {
        if (!std::isdigit(c)) {
            throw std::invalid_argument("Invalid digit in rubles part of price");
        }
    }
    for (unsigned char c : kopPart) {
        if (!std::isdigit(c)) {
            throw std::invalid_argument("Invalid digit in kopecks part of price");
        }
    }

    std::int64_t rub = 0;
    try {
        rub = std::stoll(rubPart);
    } catch (const std::exception&) {
        throw std::invalid_argument("Rubles value out of range");
    }

    std::int64_t kop = 0;
    if (kopPart.size() == 1) {
        kop = static_cast<std::int64_t>(kopPart[0] - '0') * 10;
    } else if (kopPart.size() == 2) {
        kop = static_cast<std::int64_t>(kopPart[0] - '0') * 10 +
              static_cast<std::int64_t>(kopPart[1] - '0');
    }
    return fromRublesAndKopecks(rub, kop);
}

std::int64_t Price::getKopecks() const noexcept {
    return kopecks_;
}

void Price::setKopecks(std::int64_t newKopecks) {
    if (newKopecks < 0) {
        throw std::invalid_argument("Price cannot be negative");
    }
    kopecks_ = newKopecks;
}

Price Price::operator+(const Price& other) const {
    return Price(kopecks_ + other.kopecks_);
}

Price Price::operator-(const Price& other) const {
    if (other.kopecks_ > kopecks_) {
        throw std::invalid_argument("Resulting price cannot be negative");
    }
    return Price(kopecks_ - other.kopecks_);
}

Price Price::multiply(int factor) const {
    if (factor < 0) {
        throw std::invalid_argument("Price multiplier cannot be negative");
    }
    return Price(kopecks_ * static_cast<std::int64_t>(factor));
}

Price Price::percentHalfUp(int percent) const {
    if (percent < 0 || percent > 100) {
        throw std::invalid_argument("Percent must be in [0, 100]");
    }
    return Price((kopecks_ * static_cast<std::int64_t>(percent) + 50) / 100);
}

bool Price::operator==(const Price& other) const noexcept { return kopecks_ == other.kopecks_; }
bool Price::operator!=(const Price& other) const noexcept { return kopecks_ != other.kopecks_; }
bool Price::operator<(const Price& other) const noexcept { return kopecks_ < other.kopecks_; }
bool Price::operator<=(const Price& other) const noexcept { return kopecks_ <= other.kopecks_; }
bool Price::operator>(const Price& other) const noexcept { return kopecks_ > other.kopecks_; }
bool Price::operator>=(const Price& other) const noexcept { return kopecks_ >= other.kopecks_; }

std::string Price::toString() const {
    const std::int64_t rub = kopecks_ / 100;
    const std::int64_t kop = kopecks_ % 100;
    std::ostringstream oss;
    oss << rub << '.' << std::setw(2) << std::setfill('0') << kop << " RUB";
    return oss.str();
}

std::ostream& operator<<(std::ostream& os, const Price& price) {
    return os << price.toString();
}

Quantity::Quantity(int val) {
    setValue(val);
}

int Quantity::getValue() const noexcept {
    return value_;
}

void Quantity::setValue(int newVal) {
    if (newVal < 0) {
        throw std::invalid_argument("Quantity cannot be negative");
    }
    value_ = newVal;
}

void Quantity::change(int delta) {
    const long long updated = static_cast<long long>(value_) + delta;
    if (updated < 0) {
        throw std::invalid_argument("Resulting quantity cannot be negative");
    }
    value_ = static_cast<int>(updated);
}

Weight::Weight(double valKg) {
    setValue(valKg);
}

double Weight::getValue() const noexcept {
    return valueKg_;
}

void Weight::setValue(double newValKg) {
    if (!std::isfinite(newValKg) || newValKg < 0.0) {
        throw std::invalid_argument("Weight cannot be negative or non-finite");
    }
    valueKg_ = newValKg;
}

std::int64_t Weight::toGramsRounded() const noexcept {
    return static_cast<std::int64_t>(std::llround(valueKg_ * 1000.0));
}

Weight Weight::operator+(const Weight& other) const {
    return Weight(valueKg_ + other.valueKg_);
}

Weight Weight::multiply(int factor) const {
    if (factor < 0) {
        throw std::invalid_argument("Weight multiplier cannot be negative");
    }
    return Weight(valueKg_ * static_cast<double>(factor));
}
