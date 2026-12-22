#include "Product.hpp"
#include "Warehouse.hpp"
#include <stdexcept>

int Product::nextId_ = 1;

Product::Product(const std::string& name, const Price& price,
                 const Quantity& quantity, const Weight& weight,
                 const std::string& category)
    : id_(nextId_++), name_(name), price_(price), quantity_(quantity),
      weight_(weight), category_(category), ownerWarehouse_(nullptr) {
    if (name_.empty()) {
        throw std::invalid_argument("Product name cannot be empty");
    }
    if (category_.empty()) {
        throw std::invalid_argument("Product category cannot be empty");
    }
}

Product::Product(const Product& other)
    : id_(other.id_), name_(other.name_), price_(other.price_),
      quantity_(other.quantity_), weight_(other.weight_),
      category_(other.category_), ownerWarehouse_(nullptr) {}

int Product::getId() const noexcept { return id_; }
const std::string& Product::getName() const noexcept { return name_; }
const Price& Product::getPrice() const noexcept { return price_; }
const Quantity& Product::getQuantity() const noexcept { return quantity_; }
const Weight& Product::getWeight() const noexcept { return weight_; }
const std::string& Product::getCategory() const noexcept { return category_; }
const Warehouse* Product::getOwnerWarehouse() const noexcept { return ownerWarehouse_; }

void Product::setPrice(const Price& newPrice) {
    price_ = newPrice;
}

void Product::changeQuantity(int delta) {
    quantity_.change(delta);
}

void Product::transferTo(Warehouse& other) {
    if (ownerWarehouse_ == nullptr) {
        throw std::logic_error("Product is not located in any warehouse");
    }
    if (ownerWarehouse_ == &other) {
        return;
    }
    ownerWarehouse_->transferProductTo(id_, other);
}

std::ostream& operator<<(std::ostream& os, const Product& product) {
    os << "Product#" << product.getId()
       << " \"" << product.getName() << "\""
       << " [cat=" << product.getCategory()
       << ", price=" << product.getPrice()
       << ", qty=" << product.getQuantity().getValue()
       << ", weight=" << product.getWeight().getValue() << "kg]";
    return os;
}

Electronics::Electronics(const std::string& name, const Price& price,
                         const Quantity& quantity, const Weight& weight)
    : Product(name, price, quantity, weight, "electronics") {}

Clothing::Clothing(const std::string& name, const Price& price,
                   const Quantity& quantity, const Weight& weight)
    : Product(name, price, quantity, weight, "clothing") {}

Food::Food(const std::string& name, const Price& price,
           const Quantity& quantity, const Weight& weight)
    : Product(name, price, quantity, weight, "food") {}
