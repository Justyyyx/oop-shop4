#include "OrderSystem.hpp"
#include <algorithm>
#include <cmath>
#include <sstream>
#include <stdexcept>

std::string toString(OrderStatus status) {
    switch (status) {
        case OrderStatus::Pending: return "pending";
        case OrderStatus::Paid: return "paid";
        case OrderStatus::Shipped: return "shipped";
        case OrderStatus::Delivered: return "delivered";
        case OrderStatus::Cancelled: return "cancelled";
    }
    return "unknown";
}

void Delivery::checkAvailable(const Order& order) const {
    if (!isAvailable(order)) {
        throw std::domain_error(name() + " delivery unavailable for order weight or region");
    }
}

CourierDelivery::CourierDelivery(double maxWeightKg, Price cost,
                                 std::unordered_set<std::string> regions,
                                 std::string version)
    : maxWeightKg_(maxWeightKg), cost_(cost),
      regions_(std::move(regions)), version_(std::move(version)) {
    if (maxWeightKg_ <= 0.0) {
        throw std::invalid_argument("Courier maxWeightKg must be positive");
    }
}

void CourierDelivery::updateTariff(const Price& newCost, std::string newVersion) {
    cost_ = newCost;
    version_ = std::move(newVersion);
}

void CourierDelivery::setMaxWeightKg(double newMaxWeightKg) {
    if (newMaxWeightKg <= 0.0) {
        throw std::invalid_argument("Courier maxWeightKg must be positive");
    }
    maxWeightKg_ = newMaxWeightKg;
}

void CourierDelivery::setSupportedRegions(std::unordered_set<std::string> regions) {
    regions_ = std::move(regions);
}

std::string CourierDelivery::tariffFingerprint() const {
    return version_ + "|" + std::to_string(cost_.getKopecks()) +
           "|" + std::to_string(static_cast<std::int64_t>(std::llround(maxWeightKg_ * 1000.0)));
}

std::string CourierDelivery::describeTariff() const {
    std::ostringstream oss;
    oss << name() << " (" << cost_.toString() << ", <=" << maxWeightKg_
        << "kg, " << getEstimatedTime() << ", " << version_ << ")";
    return oss.str();
}

bool CourierDelivery::isAvailable(const Order& order) const {
    return regions_.count(order.getRegion()) > 0 &&
           order.totalWeight().getValue() <= maxWeightKg_;
}

Price CourierDelivery::getCost(const Order& order) const {
    checkAvailable(order);
    return cost_;
}

PickupDelivery::PickupDelivery(std::unordered_set<std::string> regions, std::string version)
    : regions_(std::move(regions)), version_(std::move(version)) {}

void PickupDelivery::setSupportedRegions(std::unordered_set<std::string> regions) {
    regions_ = std::move(regions);
}

std::string PickupDelivery::tariffFingerprint() const {
    return version_ + "|0|unlimited";
}

std::string PickupDelivery::describeTariff() const {
    std::ostringstream oss;
    oss << name() << " (0.00 RUB, unlimited, " << getEstimatedTime() << ", " << version_ << ")";
    return oss.str();
}

bool PickupDelivery::isAvailable(const Order& order) const {
    return regions_.count(order.getRegion()) > 0;
}

Price PickupDelivery::getCost(const Order& order) const {
    checkAvailable(order);
    return Price::fromKopecks(0);
}

PostalDelivery::PostalDelivery(double maxWeightKg, Price cost,
                               std::unordered_set<std::string> regions,
                               std::string version)
    : maxWeightKg_(maxWeightKg), cost_(cost),
      regions_(std::move(regions)), version_(std::move(version)) {
    if (maxWeightKg_ <= 0.0) {
        throw std::invalid_argument("Postal maxWeightKg must be positive");
    }
}

void PostalDelivery::updateTariff(const Price& newCost, std::string newVersion) {
    cost_ = newCost;
    version_ = std::move(newVersion);
}

void PostalDelivery::setMaxWeightKg(double newMaxWeightKg) {
    if (newMaxWeightKg <= 0.0) {
        throw std::invalid_argument("Postal maxWeightKg must be positive");
    }
    maxWeightKg_ = newMaxWeightKg;
}

void PostalDelivery::setSupportedRegions(std::unordered_set<std::string> regions) {
    regions_ = std::move(regions);
}

std::string PostalDelivery::tariffFingerprint() const {
    return version_ + "|" + std::to_string(cost_.getKopecks()) +
           "|" + std::to_string(static_cast<std::int64_t>(std::llround(maxWeightKg_ * 1000.0)));
}

std::string PostalDelivery::describeTariff() const {
    std::ostringstream oss;
    oss << name() << " (" << cost_.toString() << ", <=" << maxWeightKg_
        << "kg, " << getEstimatedTime() << ", " << version_ << ")";
    return oss.str();
}

bool PostalDelivery::isAvailable(const Order& order) const {
    return regions_.count(order.getRegion()) > 0 &&
           order.totalWeight().getValue() <= maxWeightKg_;
}

Price PostalDelivery::getCost(const Order& order) const {
    checkAvailable(order);
    return cost_;
}

DeliveryProxy::DeliveryProxy(std::shared_ptr<Delivery> target, LogSink logSink)
    : target_(std::move(target)), logSink_(std::move(logSink)) {
    if (!target_) {
        throw std::invalid_argument("DeliveryProxy target cannot be null");
    }
}

void DeliveryProxy::setTarget(std::shared_ptr<Delivery> target) {
    if (!target) {
        throw std::invalid_argument("DeliveryProxy target cannot be null");
    }
    target_ = std::move(target);
    cache_.clear();
}

std::string DeliveryProxy::name() const { return target_->name(); }
std::string DeliveryProxy::tariffVersion() const { return target_->tariffVersion(); }
std::string DeliveryProxy::tariffFingerprint() const { return target_->tariffFingerprint(); }
std::string DeliveryProxy::describeTariff() const { return target_->describeTariff(); }
std::string DeliveryProxy::getEstimatedTime() const { return target_->getEstimatedTime(); }

std::string DeliveryProxy::makeKey(const Order& order) const {
    std::ostringstream oss;
    oss << target_->name() << "|"
        << target_->tariffFingerprint() << "|"
        << order.getRegion() << "|"
        << order.totalWeight().toGramsRounded() << "g";
    return oss.str();
}

void DeliveryProxy::recordLog(const std::string& entry) const {
    logs_.push_back(entry);
    if (logSink_) {
        logSink_(entry);
    }
}

bool DeliveryProxy::isAvailable(const Order& order) const {
    return target_->isAvailable(order);
}

Price DeliveryProxy::getCost(const Order& order) const {
    const std::string key = makeKey(order);

    auto cached = cache_.find(key);
    if (cached != cache_.end()) {
        if (!target_->isAvailable(order)) {
            cache_.erase(cached);
            recordLog("[DENIED] " + key);
            throw std::domain_error("Delivery unavailable for " + key);
        }
        recordLog("[CACHE_HIT] " + key + " -> " + cached->second.toString());
        return cached->second;
    }

    try {
        Price cost = target_->getCost(order);
        cache_[key] = cost;
        recordLog("[CALC] " + key + " -> " + cost.toString());
        return cost;
    } catch (const std::domain_error&) {
        recordLog("[DENIED] " + key);
        throw;
    }
}

PercentageDiscount::PercentageDiscount(int percent) : percent_(percent) {
    if (percent_ < 0 || percent_ > 100) {
        throw std::invalid_argument("Discount percent must be in [0, 100]");
    }
}

void PercentageDiscount::apply(const Order&, QuoteBreakdown& quote) const {
    const Price disc = quote.itemsAfterDiscount.percentHalfUp(percent_);
    quote.discountAmount = quote.discountAmount + disc;
    quote.itemsAfterDiscount = quote.itemsAfterDiscount - disc;
}

void FreeShippingDiscount::apply(const Order&, QuoteBreakdown& quote) const {
    quote.deliveryCost = Price::fromKopecks(0);
    quote.freeShippingApplied = true;
}

CashbackDiscount::CashbackDiscount(int percent) : percent_(percent) {
    if (percent_ < 0 || percent_ > 100) {
        throw std::invalid_argument("Cashback percent must be in [0, 100]");
    }
}

void CashbackDiscount::apply(const Order&, QuoteBreakdown& quote) const {
    const Price cb = quote.itemsAfterDiscount.percentHalfUp(percent_);
    quote.cashbackEarned = quote.cashbackEarned + cb;
}

GiftDiscount::GiftDiscount(std::string giftName) : giftName_(std::move(giftName)) {
    if (giftName_.empty()) {
        throw std::invalid_argument("Gift name cannot be empty");
    }
}

void GiftDiscount::apply(const Order&, QuoteBreakdown& quote) const {
    if (std::find(quote.gifts.begin(), quote.gifts.end(), giftName_) == quote.gifts.end()) {
        quote.gifts.push_back(giftName_);
    }
}

Order::Order(int id, std::string customerId, std::string region)
    : id_(id), customerId_(std::move(customerId)), region_(std::move(region)) {
    if (customerId_.empty()) {
        throw std::invalid_argument("customerId cannot be empty");
    }
    if (region_.empty()) {
        throw std::invalid_argument("region cannot be empty");
    }
}

void Order::subscribe(IOrderObserver* observer) {
    if (!observer) return;
    if (std::find(observers_.begin(), observers_.end(), observer) == observers_.end()) {
        observers_.push_back(observer);
    }
}

void Order::unsubscribe(IOrderObserver* observer) {
    observers_.erase(std::remove(observers_.begin(), observers_.end(), observer), observers_.end());
}

void Order::notify(OrderStatus oldStatus, OrderStatus newStatus,
                   const Price& amount, const std::string& note) {
    if (oldStatus == newStatus) return;
    const OrderEvent ev{id_, customerId_, oldStatus, newStatus, amount, note};
    auto snapshot = observers_;
    for (IOrderObserver* obs : snapshot) {
        if (obs) obs->onOrderStatusChanged(ev);
    }
}

void Order::addItem(const Product& product, int quantity) {
    if (status_ != OrderStatus::Pending) {
        throw std::logic_error("Cannot modify items after order is finalized");
    }
    if (quantity <= 0) {
        throw std::invalid_argument("Order item quantity must be positive");
    }
    items_.push_back(OrderItem{
        product.getId(),
        product.getName(),
        product.getCategory(),
        product.getPrice(),
        quantity,
        product.getWeight(),
        false
    });
}

void Order::removeItem(int productId) {
    if (status_ != OrderStatus::Pending) {
        throw std::logic_error("Cannot modify items after order is finalized");
    }
    auto it = std::find_if(items_.begin(), items_.end(), [productId](const OrderItem& item) {
        return !item.isGift && item.productId == productId;
    });
    if (it == items_.end()) {
        throw std::out_of_range("Order item with given productId not found");
    }
    items_.erase(it);
}

void Order::applyDiscount(const std::shared_ptr<DiscountStrategy>& discount) {
    if (!discount) {
        throw std::invalid_argument("Discount strategy cannot be null");
    }
    if (status_ != OrderStatus::Pending) {
        throw std::logic_error("Cannot add discounts after order is paid");
    }
    const std::string newId = discount->id();
    for (const auto& existing : discounts_) {
        if (existing->id() == newId) {
            return;
        }
    }
    discounts_.push_back(discount);
}

void Order::setRegion(const std::string& newRegion) {
    if (status_ != OrderStatus::Pending) {
        throw std::logic_error("Cannot change region after order is paid");
    }
    if (newRegion.empty()) {
        throw std::invalid_argument("Region cannot be empty");
    }
    region_ = newRegion;
}

void Order::setDelivery(const std::shared_ptr<Delivery>& delivery) {
    setDelivery(delivery, region_);
}

void Order::setDelivery(const std::shared_ptr<Delivery>& delivery, const std::string& region) {
    if (status_ != OrderStatus::Pending) {
        throw std::logic_error("Cannot change delivery after order is paid");
    }
    if (!delivery) {
        throw std::invalid_argument("Delivery cannot be null");
    }
    if (region.empty()) {
        throw std::invalid_argument("Region cannot be empty");
    }

    const std::string previousRegion = region_;
    region_ = region;
    try {
        (void)delivery->getCost(*this);
    } catch (...) {
        region_ = previousRegion;
        throw;
    }
    delivery_ = delivery;
}

Weight Order::totalWeight() const {
    Weight sum;
    for (const auto& item : items_) {
        if (!item.isGift) {
            sum = sum + item.lineWeight();
        }
    }
    return sum;
}

Price Order::itemsSubtotal() const {
    Price sum;
    for (const auto& item : items_) {
        sum = sum + item.lineSubtotal();
    }
    return sum;
}

QuoteBreakdown Order::calculateQuote() const {
    if (paidSnapshot_.has_value()) {
        return *paidSnapshot_;
    }

    QuoteBreakdown q;
    q.itemsSubtotal = itemsSubtotal();
    q.itemsAfterDiscount = q.itemsSubtotal;
    if (delivery_) {
        q.deliveryCost = delivery_->getCost(*this);
    }

    std::vector<std::shared_ptr<DiscountStrategy>> ordered = discounts_;
    std::stable_sort(ordered.begin(), ordered.end(),
                     [](const auto& a, const auto& b) {
                         return a->priority() < b->priority();
                     });

    for (const auto& d : ordered) {
        d->apply(*this, q);
    }

    q.totalPayable = q.itemsAfterDiscount + q.deliveryCost;
    return q;
}

void Order::pay() {
    if (status_ == OrderStatus::Paid || status_ == OrderStatus::Shipped ||
        status_ == OrderStatus::Delivered) {
        return;
    }
    if (status_ == OrderStatus::Cancelled) {
        throw std::logic_error("Cannot pay cancelled order");
    }
    if (items_.empty()) {
        throw std::logic_error("Cannot pay empty order");
    }

    QuoteBreakdown snapshot = calculateQuote();
    paidSnapshot_ = snapshot;
    cashbackBalance_ = snapshot.cashbackEarned;

    for (const auto& giftName : snapshot.gifts) {
        items_.push_back(OrderItem{0, giftName, "gift", Price::fromKopecks(0), 1, Weight(0.0), true});
    }

    const OrderStatus old = status_;
    status_ = OrderStatus::Paid;
    notify(old, status_, snapshot.totalPayable, "order paid");
}

void Order::ship() {
    if (status_ == OrderStatus::Shipped) return;
    if (status_ != OrderStatus::Paid) {
        throw std::logic_error("Order must be paid before shipping");
    }
    const OrderStatus old = status_;
    status_ = OrderStatus::Shipped;
    notify(old, status_, paidSnapshot_->totalPayable, "order shipped");
}

void Order::deliver() {
    if (status_ == OrderStatus::Delivered) return;
    if (status_ != OrderStatus::Shipped) {
        throw std::logic_error("Order must be shipped before delivery");
    }
    const OrderStatus old = status_;
    status_ = OrderStatus::Delivered;
    notify(old, status_, paidSnapshot_->totalPayable, "order delivered");
}

void Order::cancel() {
    if (status_ == OrderStatus::Cancelled) return;
    if (status_ == OrderStatus::Shipped || status_ == OrderStatus::Delivered) {
        throw std::logic_error("Cannot cancel shipped or delivered order");
    }
    const OrderStatus old = status_;
    const Price amount = paidSnapshot_.has_value() ? paidSnapshot_->totalPayable : Price::fromKopecks(0);
    if (old == OrderStatus::Paid) {
        cashbackBalance_ = Price::fromKopecks(0);
    }
    status_ = OrderStatus::Cancelled;
    notify(old, status_, amount, "order cancelled");
}

std::string Order::toStringSummary() const {
    const QuoteBreakdown q = calculateQuote();
    std::ostringstream oss;
    oss << "Order #" << id_
        << " [" << customerId_ << ", " << region_ << "]"
        << " status=" << toString(status_)
        << " delivery=" << getDeliveryName()
        << " items=" << items_.size()
        << " weight=" << totalWeight().getValue() << "kg"
        << " subtotal=" << q.itemsSubtotal.toString()
        << " discount=" << q.discountAmount.toString()
        << " deliveryCost=" << q.deliveryCost.toString()
        << " total=" << q.totalPayable.toString()
        << " cashback=" << cashbackBalance_.toString();
    return oss.str();
}

std::ostream& operator<<(std::ostream& os, const Order& order) {
    return os << order.toStringSummary();
}

OrderManager::OrderManager(size_t maxActivePerCustomer, std::shared_ptr<ILogger> logger)
    : maxActivePerCustomer_(maxActivePerCustomer), logger_(std::move(logger)) {
    if (maxActivePerCustomer_ == 0) {
        throw std::invalid_argument("maxActivePerCustomer must be greater than 0");
    }
}

void OrderManager::setLogger(std::shared_ptr<ILogger> logger) {
    logger_ = std::move(logger);
}

void OrderManager::logOrderEvent(LogLevel level, const std::string& message) const {
    if (logger_) {
        logger_->log(LogEvent(level, "ORDER", message));
    }
}

bool OrderManager::isActive(OrderStatus s) noexcept {
    return s == OrderStatus::Pending || s == OrderStatus::Paid || s == OrderStatus::Shipped;
}

void OrderManager::subscribe(IOrderObserver* observer) {
    if (!observer) return;
    if (std::find(externalObservers_.begin(), externalObservers_.end(), observer) ==
        externalObservers_.end()) {
        externalObservers_.push_back(observer);
    }
    for (auto& o : orders_) {
        o->subscribe(observer);
    }
}

void OrderManager::unsubscribe(IOrderObserver* observer) {
    externalObservers_.erase(
        std::remove(externalObservers_.begin(), externalObservers_.end(), observer),
        externalObservers_.end());
    for (auto& o : orders_) {
        o->unsubscribe(observer);
    }
}

size_t OrderManager::activeOrdersCount(const std::string& customerId) const {
    auto it = activeCounts_.find(customerId);
    return it == activeCounts_.end() ? 0 : it->second;
}

bool OrderManager::canCreateOrder(const std::string& customerId) const {
    return !customerId.empty() && activeOrdersCount(customerId) < maxActivePerCustomer_;
}

std::unique_ptr<Order> OrderManager::createDraftOrder(const std::string& customerId,
                                                      const std::string& region) {
    if (customerId.empty() || region.empty()) {
        throw std::invalid_argument("customerId and region must be non-empty");
    }
    if (!canCreateOrder(customerId)) {
        throw std::runtime_error("Active order limit exceeded for customer: " + customerId);
    }
    return std::make_unique<Order>(nextOrderId_, customerId, region);
}

Order& OrderManager::commitOrder(std::unique_ptr<Order> order) {
    if (!order) {
        throw std::invalid_argument("Cannot commit null order");
    }
    const std::string customerId = order->getCustomerId();
    if (!canCreateOrder(customerId)) {
        throw std::runtime_error("Active order limit exceeded for customer: " + customerId);
    }
    if (order->getId() >= nextOrderId_) {
        nextOrderId_ = order->getId() + 1;
    }

    order->subscribe(this);
    for (IOrderObserver* obs : externalObservers_) {
        order->subscribe(obs);
    }
    Order& ref = *order;
    orders_.push_back(std::move(order));
    uniqueCustomers_.insert(customerId);
    activeCounts_[customerId] += 1;

    std::ostringstream oss;
    oss << "created " << ref;
    logOrderEvent(LogLevel::INFO, oss.str());
    return ref;
}

Order& OrderManager::createOrder(const std::string& customerId, const std::string& region) {
    auto draft = createDraftOrder(customerId, region);
    return commitOrder(std::move(draft));
}

Order* OrderManager::findById(int orderId) noexcept {
    for (auto& o : orders_) {
        if (o->getId() == orderId) return o.get();
    }
    return nullptr;
}

const Order* OrderManager::findById(int orderId) const noexcept {
    for (const auto& o : orders_) {
        if (o->getId() == orderId) return o.get();
    }
    return nullptr;
}

std::vector<const Order*> OrderManager::listOrders() const {
    std::vector<const Order*> result;
    result.reserve(orders_.size());
    for (const auto& o : orders_) {
        result.push_back(o.get());
    }
    return result;
}

void OrderManager::onOrderStatusChanged(const OrderEvent& event) {
    const bool wasActive = isActive(event.oldStatus);
    const bool nowActive = isActive(event.newStatus);
    if (wasActive && !nowActive && activeCounts_[event.customerId] > 0) {
        activeCounts_[event.customerId] -= 1;
    }

    const Order* order = findById(event.orderId);
    Price refundedAmount;
    bool refundRecorded = false;

    if (event.newStatus == OrderStatus::Paid && paidOrderIds_.insert(event.orderId).second) {
        grossPaidTotal_ = grossPaidTotal_ + event.amountSnapshot;
    } else if (event.newStatus == OrderStatus::Cancelled &&
               event.oldStatus == OrderStatus::Paid &&
               refundedOrderIds_.insert(event.orderId).second) {
        if (order && order->hasPaidSnapshot() &&
            order->getPaidTotalSnapshot() != event.amountSnapshot) {
            throw std::logic_error("Refund amount mismatch with paid snapshot for order #" +
                                   std::to_string(event.orderId));
        }
        refundsTotal_ = refundsTotal_ + event.amountSnapshot;
        refundedAmount = event.amountSnapshot;
        refundRecorded = true;
    }

    std::ostringstream oss;
    oss << "status " << toString(event.oldStatus) << " -> " << toString(event.newStatus);
    if (refundRecorded) {
        oss << " (refund=" << refundedAmount << ")";
    }
    oss << ": ";
    if (order) {
        oss << *order;
    } else {
        oss << "Order #" << event.orderId << " [" << event.customerId << "]";
    }
    logOrderEvent(LogLevel::INFO, oss.str());
}
