#pragma once
#include "Attributes.hpp"
#include <memory>
#include <ostream>
#include <string>

class Warehouse;

class Product {
    friend class Warehouse;

private:
    static int nextId_;
    int id_;
    std::string name_;
    Price price_;
    Quantity quantity_;
    Weight weight_;
    std::string category_;
    Warehouse* ownerWarehouse_ = nullptr;

    void setOwnerWarehouse(Warehouse* owner) noexcept { ownerWarehouse_ = owner; }

public:
    Product(const std::string& name, const Price& price,
            const Quantity& quantity, const Weight& weight,
            const std::string& category);
    virtual ~Product() = default;

    Product(const Product& other);
    Product& operator=(const Product&) = delete;
    Product(Product&&) = delete;
    Product& operator=(Product&&) = delete;

    virtual std::unique_ptr<Product> clone() const = 0;
    virtual void transferTo(Warehouse& other);

    int getId() const noexcept;
    const std::string& getName() const noexcept;
    const Price& getPrice() const noexcept;
    const Quantity& getQuantity() const noexcept;
    const Weight& getWeight() const noexcept;
    const std::string& getCategory() const noexcept;
    const Warehouse* getOwnerWarehouse() const noexcept;

    void setPrice(const Price& newPrice);
    void changeQuantity(int delta);
};

std::ostream& operator<<(std::ostream& os, const Product& product);

class Electronics : public Product {
public:
    Electronics(const std::string& name, const Price& price,
                const Quantity& quantity, const Weight& weight);
};

class Clothing : public Product {
public:
    Clothing(const std::string& name, const Price& price,
             const Quantity& quantity, const Weight& weight);
};

class Food : public Product {
public:
    Food(const std::string& name, const Price& price,
         const Quantity& quantity, const Weight& weight);
};
