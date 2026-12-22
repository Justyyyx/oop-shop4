#include "ProductFactory.hpp"

std::unique_ptr<Product> SmartphoneFactory::createProduct(
    const std::string& name, const Price& price,
    const Quantity& quantity, const Weight& weight) const {
    return std::make_unique<Smartphone>(name, price, quantity, weight);
}

std::unique_ptr<Product> LaptopFactory::createProduct(
    const std::string& name, const Price& price,
    const Quantity& quantity, const Weight& weight) const {
    return std::make_unique<Laptop>(name, price, quantity, weight);
}

std::unique_ptr<Product> TShirtFactory::createProduct(
    const std::string& name, const Price& price,
    const Quantity& quantity, const Weight& weight) const {
    return std::make_unique<TShirt>(name, price, quantity, weight);
}

std::unique_ptr<Product> JacketFactory::createProduct(
    const std::string& name, const Price& price,
    const Quantity& quantity, const Weight& weight) const {
    return std::make_unique<Jacket>(name, price, quantity, weight);
}

std::unique_ptr<Product> MilkFactory::createProduct(
    const std::string& name, const Price& price,
    const Quantity& quantity, const Weight& weight) const {
    return std::make_unique<Milk>(name, price, quantity, weight);
}

std::unique_ptr<Product> BreadFactory::createProduct(
    const std::string& name, const Price& price,
    const Quantity& quantity, const Weight& weight) const {
    return std::make_unique<Bread>(name, price, quantity, weight);
}
