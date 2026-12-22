#include "Warehouse.hpp"
#include <sstream>
#include <stdexcept>
#include <utility>

void Warehouse::Iterator::skipEmpty() noexcept {
    while (current_ != end_ && !(*current_)) {
        ++current_;
    }
}

Warehouse::Iterator::Iterator(Container::iterator current, Container::iterator end) noexcept
    : current_(current), end_(end) {
    skipEmpty();
}

Warehouse::Iterator::reference Warehouse::Iterator::operator*() const noexcept {
    return **current_;
}

Warehouse::Iterator::pointer Warehouse::Iterator::operator->() const noexcept {
    return current_->get();
}

Warehouse::Iterator& Warehouse::Iterator::operator++() noexcept {
    ++current_;
    skipEmpty();
    return *this;
}

Warehouse::Iterator Warehouse::Iterator::operator++(int) noexcept {
    Iterator tmp = *this;
    ++(*this);
    return tmp;
}

bool Warehouse::Iterator::operator==(const Iterator& other) const noexcept {
    return current_ == other.current_;
}

bool Warehouse::Iterator::operator!=(const Iterator& other) const noexcept {
    return current_ != other.current_;
}

void Warehouse::ConstIterator::skipEmpty() noexcept {
    while (current_ != end_ && !(*current_)) {
        ++current_;
    }
}

Warehouse::ConstIterator::ConstIterator(Container::const_iterator current,
                                        Container::const_iterator end) noexcept
    : current_(current), end_(end) {
    skipEmpty();
}

Warehouse::ConstIterator::reference Warehouse::ConstIterator::operator*() const noexcept {
    return **current_;
}

Warehouse::ConstIterator::pointer Warehouse::ConstIterator::operator->() const noexcept {
    return current_->get();
}

Warehouse::ConstIterator& Warehouse::ConstIterator::operator++() noexcept {
    ++current_;
    skipEmpty();
    return *this;
}

Warehouse::ConstIterator Warehouse::ConstIterator::operator++(int) noexcept {
    ConstIterator tmp = *this;
    ++(*this);
    return tmp;
}

bool Warehouse::ConstIterator::operator==(const ConstIterator& other) const noexcept {
    return current_ == other.current_;
}

bool Warehouse::ConstIterator::operator!=(const ConstIterator& other) const noexcept {
    return current_ != other.current_;
}

void Warehouse::rebindOwners() noexcept {
    for (auto& slot : slots_) {
        if (slot) {
            slot->setOwnerWarehouse(this);
        }
    }
}

void Warehouse::logWarehouseEvent(LogLevel level, const std::string& message) const {
    if (logger_) {
        logger_->log(LogEvent(level, "WAREHOUSE", message));
    }
}

Warehouse::Warehouse(size_t maxSize, std::string name, std::shared_ptr<ILogger> logger)
    : name_(std::move(name)), slots_(maxSize), occupiedCount_(0), logger_(std::move(logger)) {
    if (maxSize == 0) {
        throw std::invalid_argument("Warehouse maxSize must be greater than 0");
    }
    if (name_.empty()) {
        name_ = "main";
    }
}

Warehouse::Warehouse(const Warehouse& other)
    : name_(other.name_), slots_(other.slots_.size()), occupiedCount_(0), logger_(other.logger_) {
    for (size_t i = 0; i < other.slots_.size(); ++i) {
        if (other.slots_[i]) {
            slots_[i] = other.slots_[i]->clone();
            slots_[i]->setOwnerWarehouse(this);
            ++occupiedCount_;
        }
    }
}

Warehouse& Warehouse::operator=(const Warehouse& other) {
    if (this == &other) {
        return *this;
    }
    Warehouse copy(other);
    std::swap(name_, copy.name_);
    std::swap(slots_, copy.slots_);
    std::swap(occupiedCount_, copy.occupiedCount_);
    std::swap(logger_, copy.logger_);
    rebindOwners();
    copy.rebindOwners();
    return *this;
}

Warehouse::Warehouse(Warehouse&& other) noexcept
    : name_(std::move(other.name_)),
      slots_(std::move(other.slots_)),
      occupiedCount_(other.occupiedCount_),
      logger_(std::move(other.logger_)) {
    other.slots_.clear();
    other.occupiedCount_ = 0;
    rebindOwners();
}

Warehouse& Warehouse::operator=(Warehouse&& other) noexcept {
    if (this == &other) {
        return *this;
    }
    name_ = std::move(other.name_);
    slots_ = std::move(other.slots_);
    occupiedCount_ = other.occupiedCount_;
    logger_ = std::move(other.logger_);
    other.slots_.clear();
    other.occupiedCount_ = 0;
    rebindOwners();
    return *this;
}

void Warehouse::setLogger(std::shared_ptr<ILogger> logger) {
    logger_ = std::move(logger);
}

void Warehouse::addProductInternal(std::unique_ptr<Product> product, bool emitLog) {
    if (!product) {
        throw std::invalid_argument("Cannot add null product");
    }
    if (product->getOwnerWarehouse() != nullptr) {
        throw std::logic_error("Product already belongs to another warehouse");
    }
    if (occupiedCount_ >= slots_.size()) {
        throw std::overflow_error("Warehouse capacity limit reached");
    }
    if (findById(product->getId()) != nullptr) {
        throw std::invalid_argument("Duplicate product ID in warehouse");
    }

    for (auto& slot : slots_) {
        if (!slot) {
            product->setOwnerWarehouse(this);
            const Product* inserted = product.get();
            slot = std::move(product);
            ++occupiedCount_;
            if (emitLog) {
                std::ostringstream oss;
                oss << "warehouse " << name_ << ": received " << *inserted;
                logWarehouseEvent(LogLevel::INFO, oss.str());
            }
            return;
        }
    }
    throw std::overflow_error("No free slot available in warehouse");
}

void Warehouse::addProduct(std::unique_ptr<Product> product) {
    addProductInternal(std::move(product), true);
}

void Warehouse::removeById(int id) {
    for (auto& slot : slots_) {
        if (slot && slot->getId() == id) {
            std::ostringstream oss;
            oss << "warehouse " << name_ << ": removed " << *slot;
            slot->setOwnerWarehouse(nullptr);
            slot.reset();
            --occupiedCount_;
            logWarehouseEvent(LogLevel::INFO, oss.str());
            return;
        }
    }
    throw std::out_of_range("Product with given ID not found");
}

void Warehouse::removeByIndex(size_t slotIndex) {
    if (slotIndex >= slots_.size() || !slots_[slotIndex]) {
        throw std::out_of_range("Invalid or empty slot index");
    }
    std::ostringstream oss;
    oss << "warehouse " << name_ << ": removed slot[" << slotIndex << "] " << *slots_[slotIndex];
    slots_[slotIndex]->setOwnerWarehouse(nullptr);
    slots_[slotIndex].reset();
    --occupiedCount_;
    logWarehouseEvent(LogLevel::INFO, oss.str());
}

void Warehouse::changeProductStock(int id, int delta, const std::string& reason) {
    Product* product = findById(id);
    if (!product) {
        throw std::out_of_range("Product with given ID not found");
    }
    const int oldQty = product->getQuantity().getValue();
    product->changeQuantity(delta);
    std::ostringstream oss;
    oss << "warehouse " << name_ << ": " << reason
        << " (delta=" << delta << ", " << oldQty << " -> " << product->getQuantity().getValue()
        << ") " << *product;
    logWarehouseEvent(LogLevel::INFO, oss.str());
}

void Warehouse::transferProductTo(int productId, Warehouse& destination) {
    if (this == &destination) {
        return;
    }

    size_t sourceIndex = slots_.size();
    for (size_t i = 0; i < slots_.size(); ++i) {
        if (slots_[i] && slots_[i]->getId() == productId) {
            sourceIndex = i;
            break;
        }
    }
    if (sourceIndex == slots_.size()) {
        throw std::out_of_range("Product not found in source warehouse");
    }

    if (destination.occupiedCount_ >= destination.slots_.size()) {
        throw std::overflow_error("Destination warehouse capacity limit reached");
    }
    if (destination.findById(productId) != nullptr) {
        throw std::invalid_argument("Destination warehouse already contains product with same ID");
    }

    std::unique_ptr<Product> moving = std::move(slots_[sourceIndex]);
    --occupiedCount_;
    moving->setOwnerWarehouse(nullptr);
    const Product* movedPtr = moving.get();
    destination.addProductInternal(std::move(moving), false);

    std::ostringstream oss;
    oss << "warehouse " << name_ << " -> " << destination.name_
        << ": transferred " << *movedPtr;
    logWarehouseEvent(LogLevel::INFO, oss.str());
}

const Product* Warehouse::findById(int id) const noexcept {
    for (const auto& slot : slots_) {
        if (slot && slot->getId() == id) {
            return slot.get();
        }
    }
    return nullptr;
}

Product* Warehouse::findById(int id) noexcept {
    return const_cast<Product*>(static_cast<const Warehouse*>(this)->findById(id));
}

std::vector<const Product*> Warehouse::findByCategory(const std::string& category) const {
    std::vector<const Product*> result;
    for (const auto& slot : slots_) {
        if (slot && slot->getCategory() == category) {
            result.push_back(slot.get());
        }
    }
    return result;
}

std::vector<const Product*> Warehouse::findByPrice(const Price& price) const {
    std::vector<const Product*> result;
    for (const auto& slot : slots_) {
        if (slot && slot->getPrice() == price) {
            result.push_back(slot.get());
        }
    }
    return result;
}

size_t Warehouse::size() const noexcept {
    return occupiedCount_;
}

size_t Warehouse::maxSize() const noexcept {
    return slots_.size();
}

bool Warehouse::empty() const noexcept {
    return occupiedCount_ == 0;
}

Warehouse::Iterator Warehouse::begin() noexcept {
    return Iterator(slots_.begin(), slots_.end());
}

Warehouse::Iterator Warehouse::end() noexcept {
    return Iterator(slots_.end(), slots_.end());
}

Warehouse::ConstIterator Warehouse::begin() const noexcept {
    return ConstIterator(slots_.begin(), slots_.end());
}

Warehouse::ConstIterator Warehouse::end() const noexcept {
    return ConstIterator(slots_.end(), slots_.end());
}

std::ostream& operator<<(std::ostream& os, const Warehouse& warehouse) {
    os << "Warehouse[" << warehouse.getName() << "] ("
       << warehouse.size() << "/" << warehouse.maxSize() << "): ";
    if (warehouse.empty()) {
        os << "empty";
        return os;
    }
    bool first = true;
    for (const auto& product : warehouse) {
        if (!first) os << ", ";
        os << product.getName() << "(#" << product.getId()
           << ")=" << product.getQuantity().getValue();
        first = false;
    }
    return os;
}
