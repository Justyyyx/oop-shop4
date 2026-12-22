#pragma once
#include "ConcreteProducts.hpp"
#include <memory>
#include <string>

class ProductFactory {
public:
    virtual ~ProductFactory() = default;
    virtual std::unique_ptr<Product> createProduct(
        const std::string& name,
        const Price& price,
        const Quantity& quantity,
        const Weight& weight) const = 0;
};

class SmartphoneFactory final : public ProductFactory {
public:
    std::unique_ptr<Product> createProduct(
        const std::string& name, const Price& price,
        const Quantity& quantity, const Weight& weight) const override;
};

class LaptopFactory final : public ProductFactory {
public:
    std::unique_ptr<Product> createProduct(
        const std::string& name, const Price& price,
        const Quantity& quantity, const Weight& weight) const override;
};

class TShirtFactory final : public ProductFactory {
public:
    std::unique_ptr<Product> createProduct(
        const std::string& name, const Price& price,
        const Quantity& quantity, const Weight& weight) const override;
};

class JacketFactory final : public ProductFactory {
public:
    std::unique_ptr<Product> createProduct(
        const std::string& name, const Price& price,
        const Quantity& quantity, const Weight& weight) const override;
};

class MilkFactory final : public ProductFactory {
public:
    std::unique_ptr<Product> createProduct(
        const std::string& name, const Price& price,
        const Quantity& quantity, const Weight& weight) const override;
};

class BreadFactory final : public ProductFactory {
public:
    std::unique_ptr<Product> createProduct(
        const std::string& name, const Price& price,
        const Quantity& quantity, const Weight& weight) const override;
};
