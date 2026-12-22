#pragma once
#include "Product.hpp"

class Smartphone final : public Electronics {
public:
    Smartphone(const std::string& name, const Price& price,
               const Quantity& quantity, const Weight& weight);
    std::unique_ptr<Product> clone() const override;
};

class Laptop final : public Electronics {
public:
    Laptop(const std::string& name, const Price& price,
           const Quantity& quantity, const Weight& weight);
    std::unique_ptr<Product> clone() const override;
};

class TShirt final : public Clothing {
public:
    TShirt(const std::string& name, const Price& price,
           const Quantity& quantity, const Weight& weight);
    std::unique_ptr<Product> clone() const override;
};

class Jacket final : public Clothing {
public:
    Jacket(const std::string& name, const Price& price,
           const Quantity& quantity, const Weight& weight);
    std::unique_ptr<Product> clone() const override;
};

class Milk final : public Food {
public:
    Milk(const std::string& name, const Price& price,
         const Quantity& quantity, const Weight& weight);
    std::unique_ptr<Product> clone() const override;
};

class Bread final : public Food {
public:
    Bread(const std::string& name, const Price& price,
          const Quantity& quantity, const Weight& weight);
    std::unique_ptr<Product> clone() const override;
};
