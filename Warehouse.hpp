#pragma once
#include "Logging.hpp"
#include "Product.hpp"
#include <cstddef>
#include <iterator>
#include <memory>
#include <ostream>
#include <string>
#include <vector>

class Warehouse {
public:
    using Container = std::vector<std::unique_ptr<Product>>;

    class Iterator {
    public:
        using iterator_category = std::forward_iterator_tag;
        using value_type = Product;
        using difference_type = std::ptrdiff_t;
        using pointer = Product*;
        using reference = Product&;

    private:
        Container::iterator current_;
        Container::iterator end_;

        void skipEmpty() noexcept;

    public:
        Iterator(Container::iterator current, Container::iterator end) noexcept;
        reference operator*() const noexcept;
        pointer operator->() const noexcept;
        Iterator& operator++() noexcept;
        Iterator operator++(int) noexcept;
        bool operator==(const Iterator& other) const noexcept;
        bool operator!=(const Iterator& other) const noexcept;
    };

    class ConstIterator {
    public:
        using iterator_category = std::forward_iterator_tag;
        using value_type = const Product;
        using difference_type = std::ptrdiff_t;
        using pointer = const Product*;
        using reference = const Product&;

    private:
        Container::const_iterator current_;
        Container::const_iterator end_;

        void skipEmpty() noexcept;

    public:
        ConstIterator(Container::const_iterator current, Container::const_iterator end) noexcept;
        reference operator*() const noexcept;
        pointer operator->() const noexcept;
        ConstIterator& operator++() noexcept;
        ConstIterator operator++(int) noexcept;
        bool operator==(const ConstIterator& other) const noexcept;
        bool operator!=(const ConstIterator& other) const noexcept;
    };

private:
    std::string name_;
    Container slots_;
    size_t occupiedCount_ = 0;
    std::shared_ptr<ILogger> logger_;

    void rebindOwners() noexcept;
    void addProductInternal(std::unique_ptr<Product> product, bool emitLog);
    void logWarehouseEvent(LogLevel level, const std::string& message) const;

public:
    explicit Warehouse(size_t maxSize,
                       std::string name = "main",
                       std::shared_ptr<ILogger> logger = nullptr);
    ~Warehouse() = default;

    Warehouse(const Warehouse& other);
    Warehouse& operator=(const Warehouse& other);
    Warehouse(Warehouse&& other) noexcept;
    Warehouse& operator=(Warehouse&& other) noexcept;

    void setLogger(std::shared_ptr<ILogger> logger);
    const std::string& getName() const noexcept { return name_; }

    void addProduct(std::unique_ptr<Product> product);
    void removeById(int id);
    void removeByIndex(size_t slotIndex);
    void changeProductStock(int id, int delta, const std::string& reason = "adjustment");
    void transferProductTo(int productId, Warehouse& destination);

    const Product* findById(int id) const noexcept;
    Product* findById(int id) noexcept;
    std::vector<const Product*> findByCategory(const std::string& category) const;
    std::vector<const Product*> findByPrice(const Price& price) const;

    size_t size() const noexcept;
    size_t maxSize() const noexcept;
    bool empty() const noexcept;

    Iterator begin() noexcept;
    Iterator end() noexcept;
    ConstIterator begin() const noexcept;
    ConstIterator end() const noexcept;
};

std::ostream& operator<<(std::ostream& os, const Warehouse& warehouse);
