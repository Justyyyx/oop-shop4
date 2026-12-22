#pragma once
#include "Attributes.hpp"
#include "Logging.hpp"
#include "Product.hpp"
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <ostream>
#include <string>
#include <unordered_map>
#include <unordered_set>
#include <vector>

enum class OrderStatus {
    Pending,
    Paid,
    Shipped,
    Delivered,
    Cancelled
};

std::string toString(OrderStatus status);

struct OrderEvent {
    int orderId;
    std::string customerId;
    OrderStatus oldStatus;
    OrderStatus newStatus;
    Price amountSnapshot;
    std::string note;
};

class IOrderObserver {
public:
    virtual ~IOrderObserver() = default;
    virtual void onOrderStatusChanged(const OrderEvent& event) = 0;
};

struct OrderItem {
    int productId;
    std::string name;
    std::string category;
    Price unitPriceSnapshot;
    int quantity;
    Weight unitWeight;
    bool isGift = false;

    Price lineSubtotal() const {
        return isGift ? Price::fromKopecks(0) : unitPriceSnapshot.multiply(quantity);
    }

    Weight lineWeight() const {
        return isGift ? Weight(0.0) : unitWeight.multiply(quantity);
    }
};

class Order;

class Delivery {
protected:
    void checkAvailable(const Order& order) const;

public:
    virtual ~Delivery() = default;
    virtual std::string name() const = 0;
    virtual std::string tariffVersion() const = 0;
    virtual std::string tariffFingerprint() const = 0;
    virtual std::string describeTariff() const = 0;
    virtual bool isAvailable(const Order& order) const = 0;
    virtual Price getCost(const Order& order) const = 0;
    virtual std::string getEstimatedTime() const = 0;
};

class CourierDelivery final : public Delivery {
private:
    double maxWeightKg_;
    Price cost_;
    std::unordered_set<std::string> regions_;
    std::string version_;

public:
    CourierDelivery(double maxWeightKg = 20.0,
                    Price cost = Price::fromRubles(500),
                    std::unordered_set<std::string> regions = {"SPB", "MSK", "UFA"},
                    std::string version = "v1");

    void updateTariff(const Price& newCost, std::string newVersion);
    void setMaxWeightKg(double newMaxWeightKg);
    void setSupportedRegions(std::unordered_set<std::string> regions);

    std::string name() const override { return "courier"; }
    std::string tariffVersion() const override { return version_; }
    std::string tariffFingerprint() const override;
    std::string describeTariff() const override;
    bool isAvailable(const Order& order) const override;
    Price getCost(const Order& order) const override;
    std::string getEstimatedTime() const override { return "1-2 days"; }
};

class PickupDelivery final : public Delivery {
private:
    std::unordered_set<std::string> regions_;
    std::string version_;

public:
    PickupDelivery(std::unordered_set<std::string> regions = {"SPB", "MSK", "UFA"},
                   std::string version = "v1");

    void setSupportedRegions(std::unordered_set<std::string> regions);

    std::string name() const override { return "pickup"; }
    std::string tariffVersion() const override { return version_; }
    std::string tariffFingerprint() const override;
    std::string describeTariff() const override;
    bool isAvailable(const Order& order) const override;
    Price getCost(const Order& order) const override;
    std::string getEstimatedTime() const override { return "1-3 days"; }
};

class PostalDelivery final : public Delivery {
private:
    double maxWeightKg_;
    Price cost_;
    std::unordered_set<std::string> regions_;
    std::string version_;

public:
    PostalDelivery(double maxWeightKg = 10.0,
                   Price cost = Price::fromRubles(200),
                   std::unordered_set<std::string> regions = {"SPB", "MSK", "UFA", "RU"},
                   std::string version = "v1");

    void updateTariff(const Price& newCost, std::string newVersion);
    void setMaxWeightKg(double newMaxWeightKg);
    void setSupportedRegions(std::unordered_set<std::string> regions);

    std::string name() const override { return "postal"; }
    std::string tariffVersion() const override { return version_; }
    std::string tariffFingerprint() const override;
    std::string describeTariff() const override;
    bool isAvailable(const Order& order) const override;
    Price getCost(const Order& order) const override;
    std::string getEstimatedTime() const override { return "5-10 days"; }
};

class DeliveryProxy final : public Delivery {
public:
    using LogSink = std::function<void(const std::string&)>;

private:
    std::shared_ptr<Delivery> target_;
    LogSink logSink_;
    mutable std::unordered_map<std::string, Price> cache_;
    mutable std::vector<std::string> logs_;

    std::string makeKey(const Order& order) const;
    void recordLog(const std::string& entry) const;

public:
    explicit DeliveryProxy(std::shared_ptr<Delivery> target, LogSink logSink = nullptr);

    void setTarget(std::shared_ptr<Delivery> target);
    void invalidateCache() const noexcept { cache_.clear(); }
    size_t cacheSize() const noexcept { return cache_.size(); }

    std::string name() const override;
    std::string tariffVersion() const override;
    std::string tariffFingerprint() const override;
    std::string describeTariff() const override;
    bool isAvailable(const Order& order) const override;
    Price getCost(const Order& order) const override;
    std::string getEstimatedTime() const override;

    const std::vector<std::string>& logs() const noexcept { return logs_; }
};

struct QuoteBreakdown {
    Price itemsSubtotal;
    Price discountAmount;
    Price itemsAfterDiscount;
    Price deliveryCost;
    Price cashbackEarned;
    Price totalPayable;
    bool freeShippingApplied = false;
    std::vector<std::string> gifts;
};

class DiscountStrategy {
public:
    virtual ~DiscountStrategy() = default;
    virtual std::string id() const = 0;
    virtual int priority() const noexcept = 0;
    virtual void apply(const Order& order, QuoteBreakdown& quote) const = 0;
};

class PercentageDiscount final : public DiscountStrategy {
private:
    int percent_;

public:
    explicit PercentageDiscount(int percent = 10);
    std::string id() const override { return "percentage_" + std::to_string(percent_); }
    int priority() const noexcept override { return 10; }
    void apply(const Order& order, QuoteBreakdown& quote) const override;
};

class FreeShippingDiscount final : public DiscountStrategy {
public:
    std::string id() const override { return "free_shipping"; }
    int priority() const noexcept override { return 20; }
    void apply(const Order& order, QuoteBreakdown& quote) const override;
};

class CashbackDiscount final : public DiscountStrategy {
private:
    int percent_;

public:
    explicit CashbackDiscount(int percent = 5);
    std::string id() const override { return "cashback_" + std::to_string(percent_); }
    int priority() const noexcept override { return 30; }
    void apply(const Order& order, QuoteBreakdown& quote) const override;
};

class GiftDiscount final : public DiscountStrategy {
private:
    std::string giftName_;

public:
    explicit GiftDiscount(std::string giftName = "Sticker Pack (Gift)");
    std::string id() const override { return "gift:" + giftName_; }
    int priority() const noexcept override { return 40; }
    void apply(const Order& order, QuoteBreakdown& quote) const override;
};

class Order {
private:
    int id_;
    std::string customerId_;
    std::string region_;
    OrderStatus status_ = OrderStatus::Pending;

    std::vector<OrderItem> items_;
    std::shared_ptr<Delivery> delivery_;
    std::vector<std::shared_ptr<DiscountStrategy>> discounts_;
    std::vector<IOrderObserver*> observers_;

    std::optional<QuoteBreakdown> paidSnapshot_;
    Price cashbackBalance_;

    void notify(OrderStatus oldStatus, OrderStatus newStatus, const Price& amount, const std::string& note);

public:
    Order(int id, std::string customerId, std::string region = "SPB");

    int getId() const noexcept { return id_; }
    const std::string& getCustomerId() const noexcept { return customerId_; }
    const std::string& getRegion() const noexcept { return region_; }
    OrderStatus getStatus() const noexcept { return status_; }
    const std::vector<OrderItem>& getItems() const noexcept { return items_; }
    const Price& getCashbackBalance() const noexcept { return cashbackBalance_; }
    bool hasDelivery() const noexcept { return delivery_ != nullptr; }
    std::shared_ptr<Delivery> getDelivery() const noexcept { return delivery_; }
    std::string getDeliveryName() const { return delivery_ ? delivery_->name() : "none"; }
    bool hasPaidSnapshot() const noexcept { return paidSnapshot_.has_value(); }
    Price getPaidTotalSnapshot() const {
        return paidSnapshot_.has_value() ? paidSnapshot_->totalPayable : Price::fromKopecks(0);
    }

    void subscribe(IOrderObserver* observer);
    void unsubscribe(IOrderObserver* observer);

    void addItem(const Product& product, int quantity);
    void removeItem(int productId);
    void applyDiscount(const std::shared_ptr<DiscountStrategy>& discount);
    void setRegion(const std::string& newRegion);
    void setDelivery(const std::shared_ptr<Delivery>& delivery);
    void setDelivery(const std::shared_ptr<Delivery>& delivery, const std::string& region);

    Weight totalWeight() const;
    Price itemsSubtotal() const;
    QuoteBreakdown calculateQuote() const;

    void pay();
    void ship();
    void deliver();
    void cancel();

    std::string toStringSummary() const;
};

std::ostream& operator<<(std::ostream& os, const Order& order);

class OrderManager final : public IOrderObserver {
private:
    int nextOrderId_ = 1;
    size_t maxActivePerCustomer_;
    std::vector<std::unique_ptr<Order>> orders_;
    std::unordered_set<std::string> uniqueCustomers_;
    std::unordered_map<std::string, size_t> activeCounts_;

    Price grossPaidTotal_;
    Price refundsTotal_;
    std::unordered_set<int> paidOrderIds_;
    std::unordered_set<int> refundedOrderIds_;

    std::vector<IOrderObserver*> externalObservers_;
    std::shared_ptr<ILogger> logger_;

    static bool isActive(OrderStatus s) noexcept;
    void logOrderEvent(LogLevel level, const std::string& message) const;

public:
    explicit OrderManager(size_t maxActivePerCustomer = 5,
                          std::shared_ptr<ILogger> logger = nullptr);

    void setLogger(std::shared_ptr<ILogger> logger);

    void subscribe(IOrderObserver* observer);
    void unsubscribe(IOrderObserver* observer);

    bool canCreateOrder(const std::string& customerId) const;
    std::unique_ptr<Order> createDraftOrder(const std::string& customerId, const std::string& region = "SPB");
    Order& commitOrder(std::unique_ptr<Order> order);
    Order& createOrder(const std::string& customerId, const std::string& region = "SPB");

    Order* findById(int orderId) noexcept;
    const Order* findById(int orderId) const noexcept;
    std::vector<const Order*> listOrders() const;

    size_t activeOrdersCount(const std::string& customerId) const;
    size_t maxActivePerCustomer() const noexcept { return maxActivePerCustomer_; }
    size_t uniqueCustomersCount() const noexcept { return uniqueCustomers_.size(); }
    const Price& grossPaidTotal() const noexcept { return grossPaidTotal_; }
    const Price& refundsTotal() const noexcept { return refundsTotal_; }
    Price netTurnover() const { return grossPaidTotal_ - refundsTotal_; }

    void onOrderStatusChanged(const OrderEvent& event) override;
};
