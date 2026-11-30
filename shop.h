#pragma once

#include <cstdint>
#include <functional>
#include <map>
#include <memory>
#include <optional>
#include <string>
#include <unordered_map>
#include <vector>

// Денежная сумма хранится в целых копейках. Валюта проекта — российский рубль.
class Price {
public:
    Price() = default;

    static Price fromKopecks(std::int64_t value);
    static Price fromRubles(double value);
    static Price zero();
    static Price percentOf(const Price& value, int basisPoints);

    std::int64_t kopecks() const noexcept;
    std::string toString() const;

    Price operator+(const Price& other) const;
    Price operator-(const Price& other) const;
    Price& operator+=(const Price& other);
    Price& operator-=(const Price& other);

    bool operator==(const Price& other) const noexcept;
    bool operator!=(const Price& other) const noexcept;

private:
    explicit Price(std::int64_t kopecks);
    std::int64_t kopecks_ = 0;
};

// Количество товара — неотрицательное целое число.
class Quantity {
public:
    explicit Quantity(int value = 0);
    int value() const noexcept;
    void changeBy(int delta);

private:
    int value_ = 0;
};

// Масса хранится в целых граммах.
class Weight {
public:
    explicit Weight(std::int64_t grams = 0);
    static Weight fromKilograms(double kilograms);

    std::int64_t grams() const noexcept;
    std::string toString() const;
    Weight operator+(const Weight& other) const;
    Weight multipliedBy(int quantity) const;

private:
    std::int64_t grams_ = 0;
};

// Общий товарный контракт. Складской остаток не используется как количество в заказе.
class Product {
public:
    Product(int id, std::string name, std::string category,
            Price price, Quantity stock, Weight unitWeight);
    virtual ~Product() = default;

    Product(const Product&) = default;
    Product& operator=(const Product&) = default;

    int id() const noexcept;
    const std::string& name() const noexcept;
    const std::string& category() const noexcept;
    const Price& price() const noexcept;
    const Quantity& stock() const noexcept;
    const Weight& unitWeight() const noexcept;

    void setPrice(const Price& price);
    void setStock(const Quantity& stock);
    void changeStock(int delta);

    virtual std::string typeName() const;
    virtual std::unique_ptr<Product> clone() const;

private:
    int id_;
    std::string name_;
    std::string category_;
    Price price_;
    Quantity stock_;
    Weight unitWeight_;
};

class ElectronicsProduct : public Product {
public:
    ElectronicsProduct(int id, std::string name, Price price,
                       Quantity stock, Weight unitWeight);
    std::string typeName() const override;
    std::unique_ptr<Product> clone() const override;
};

class BookProduct : public Product {
public:
    BookProduct(int id, std::string name, Price price,
                Quantity stock, Weight unitWeight);
    std::string typeName() const override;
    std::unique_ptr<Product> clone() const override;
};

class ProductCatalog {
public:
    ProductCatalog() = default;
    ProductCatalog(const ProductCatalog& other);
    ProductCatalog& operator=(const ProductCatalog& other);
    ProductCatalog(ProductCatalog&&) noexcept = default;
    ProductCatalog& operator=(ProductCatalog&&) noexcept = default;

    void add(std::unique_ptr<Product> product);
    Product* find(int productId);
    const Product* find(int productId) const;
    std::size_t size() const noexcept;

private:
    std::map<int, std::unique_ptr<Product>> products_;
};

enum class Region {
    SaintPetersburg,
    Moscow,
    Other
};

std::string regionToString(Region region);

enum class OrderStatus {
    Pending,
    Paid,
    Shipped,
    Delivered,
    Cancelled
};

std::string statusToString(OrderStatus status);

class Order;

struct OrderStatusEvent {
    std::string orderId;
    std::string customerId;
    OrderStatus oldStatus;
    OrderStatus newStatus;
    Price paidAmount;
    Price cashbackAmount;
};

class IOrderObserver {
public:
    virtual ~IOrderObserver() = default;
    virtual void onOrderStatusChanged(const OrderStatusEvent& event) = 0;
};

// Интерфейс стратегии доставки.
class IDelivery {
public:
    virtual ~IDelivery() = default;
    virtual Price getCost(const Order& order) const = 0;
    virtual bool isAvailable(const Order& order) const = 0;
    virtual std::string getEstimatedTime() const = 0;
    virtual std::string name() const = 0;
    virtual std::string cacheIdentity() const = 0;
};

struct PricingContext {
    Price goodsSubtotal;
    Price goodsAfterDiscounts;
    Price goodsDiscount;
    Price deliveryCost;
    Price cashback;
    Price total;
    std::vector<std::string> gifts;
};

// Единый контракт акции. Акция меняет только переданный расчёт, а не сам заказ.
class IPromotion {
public:
    virtual ~IPromotion() = default;
    virtual std::string code() const = 0;
    virtual std::string name() const = 0;
    virtual int priority() const noexcept = 0;
    virtual void apply(PricingContext& context) const = 0;
};

class PercentageDiscount final : public IPromotion {
public:
    explicit PercentageDiscount(int basisPoints);
    std::string code() const override;
    std::string name() const override;
    int priority() const noexcept override;
    void apply(PricingContext& context) const override;

private:
    int basisPoints_;
};

class CashbackPromotion final : public IPromotion {
public:
    explicit CashbackPromotion(int basisPoints);
    std::string code() const override;
    std::string name() const override;
    int priority() const noexcept override;
    void apply(PricingContext& context) const override;

private:
    int basisPoints_;
};

class FreeDeliveryPromotion final : public IPromotion {
public:
    std::string code() const override;
    std::string name() const override;
    int priority() const noexcept override;
    void apply(PricingContext& context) const override;
};

class GiftPromotion final : public IPromotion {
public:
    explicit GiftPromotion(std::string giftName);
    std::string code() const override;
    std::string name() const override;
    int priority() const noexcept override;
    void apply(PricingContext& context) const override;

private:
    std::string giftName_;
};

struct OrderItem {
    int productId = 0;
    std::string productName;
    std::string category;
    Quantity quantity;
    Price unitPrice;
    Weight unitWeight;

    Price lineTotal() const;
    Weight totalWeight() const;
};

class Order {
public:
    Order(std::string id, std::string customerId, Region region);

    const std::string& id() const noexcept;
    const std::string& customerId() const noexcept;
    Region region() const noexcept;
    OrderStatus status() const noexcept;
    const std::vector<OrderItem>& items() const noexcept;
    Weight totalWeight() const;
    Price goodsSubtotal() const;

    void setRegion(Region region);
    void addItem(const Product& product, int quantity);
    bool removeItem(int productId);
    void setDelivery(std::shared_ptr<const IDelivery> delivery);
    bool applyPromotion(std::shared_ptr<const IPromotion> promotion);

    PricingContext calculate() const;
    Price paidAmount() const noexcept;
    Price cashbackAmount() const noexcept;
    bool pay();
    void ship();
    void deliver();
    void cancel();

    bool subscribe(IOrderObserver& observer);
    bool unsubscribe(IOrderObserver& observer);
    std::string toString() const;

private:
    void ensurePending(const std::string& operation) const;
    void changeStatus(OrderStatus newStatus);
    void notifyObservers(OrderStatus oldStatus, OrderStatus newStatus);

    std::string id_;
    std::string customerId_;
    Region region_;
    OrderStatus status_ = OrderStatus::Pending;
    std::vector<OrderItem> items_;
    std::shared_ptr<const IDelivery> delivery_;
    std::vector<std::shared_ptr<const IPromotion>> promotions_;
    std::vector<IOrderObserver*> observers_;
    std::optional<PricingContext> paidCalculation_;
};

class CourierDelivery final : public IDelivery {
public:
    Price getCost(const Order& order) const override;
    bool isAvailable(const Order& order) const override;
    std::string getEstimatedTime() const override;
    std::string name() const override;
    std::string cacheIdentity() const override;
};

class PickupDelivery final : public IDelivery {
public:
    Price getCost(const Order& order) const override;
    bool isAvailable(const Order& order) const override;
    std::string getEstimatedTime() const override;
    std::string name() const override;
    std::string cacheIdentity() const override;
};

class PostalDelivery final : public IDelivery {
public:
    Price getCost(const Order& order) const override;
    bool isAvailable(const Order& order) const override;
    std::string getEstimatedTime() const override;
    std::string name() const override;
    std::string cacheIdentity() const override;
};

// Proxy реализует тот же интерфейс, что и настоящая доставка.
class DeliveryProxy final : public IDelivery {
public:
    using Logger = std::function<void(const std::string&)>;

    explicit DeliveryProxy(std::shared_ptr<const IDelivery> realDelivery,
                           Logger logger = {});

    Price getCost(const Order& order) const override;
    bool isAvailable(const Order& order) const override;
    std::string getEstimatedTime() const override;
    std::string name() const override;
    std::string cacheIdentity() const override;

    std::size_t cacheSize() const noexcept;
    void clearCache() const;

private:
    std::string makeCacheKey(const Order& order) const;
    void writeLog(const std::string& message) const;

    std::shared_ptr<const IDelivery> realDelivery_;
    Logger logger_;
    mutable std::unordered_map<std::string, Price> cache_;
};

struct OrderStatistics {
    std::size_t uniqueCustomers = 0;
    std::size_t totalOrders = 0;
    std::size_t activeOrders = 0;
    Price grossTurnover;
    Price refunds;
    Price netTurnover;
};

class OrderManager final : public IOrderObserver {
public:
    explicit OrderManager(ProductCatalog& catalog, std::size_t activeLimitPerCustomer = 5);
    ~OrderManager() override;

    std::string createOrder(const std::string& customerId, Region region);
    Order* findOrder(const std::string& orderId);
    const Order* findOrder(const std::string& orderId) const;

    void addItem(const std::string& orderId, int productId, int quantity);
    void removeItem(const std::string& orderId, int productId);
    void setDelivery(const std::string& orderId,
                     std::shared_ptr<const IDelivery> delivery);
    void applyPromotion(const std::string& orderId,
                        std::shared_ptr<const IPromotion> promotion);

    bool payOrder(const std::string& orderId);
    void shipOrder(const std::string& orderId);
    void deliverOrder(const std::string& orderId);
    void cancelOrder(const std::string& orderId);

    std::size_t activeOrdersFor(const std::string& customerId) const;
    Price bonusBalance(const std::string& customerId) const;
    OrderStatistics statistics() const;

    void onOrderStatusChanged(const OrderStatusEvent& event) override;

private:
    Order& requireOrder(const std::string& orderId);
    const Order& requireOrder(const std::string& orderId) const;

    ProductCatalog& catalog_;
    std::size_t activeLimitPerCustomer_;
    std::uint64_t nextOrderNumber_ = 1001;
    std::map<std::string, std::unique_ptr<Order>> orders_;
    Price grossTurnover_;
    Price refunds_;
    std::unordered_map<std::string, Price> bonusBalances_;
};
