#include "shop.h"

#include <algorithm>
#include <cmath>
#include <iomanip>
#include <limits>
#include <sstream>
#include <stdexcept>
#include <utility>

namespace {
void nonNegative(std::int64_t value, const std::string& name) {
    if (value < 0) throw std::invalid_argument(name + " не может быть отрицательным");
}
std::string regionCode(Region region) {
    switch (region) {
        case Region::SaintPetersburg: return "SPB";
        case Region::Moscow: return "MOSCOW";
        case Region::Other: return "OTHER";
    }
    return "UNKNOWN";
}
void checkPercent(int value, const std::string& name) {
    if (value <= 0 || value > 10000)
        throw std::invalid_argument(name + " должен быть больше 0 и не больше 100%");
}
}

// Price, Quantity, Weight
Price::Price(std::int64_t value) : kopecks_(value) { nonNegative(value, "Цена"); }
Price Price::fromKopecks(std::int64_t value) { return Price(value); }
Price Price::fromRubles(double value) {
    if (!std::isfinite(value) || value < 0) throw std::invalid_argument("Некорректная цена в рублях");
    const long double cents = static_cast<long double>(value) * 100;
    if (cents > std::numeric_limits<std::int64_t>::max()) throw std::overflow_error("Слишком большая цена");
    return Price(static_cast<std::int64_t>(std::llround(cents)));
}
Price Price::percentOf(const Price& value, int bp) {
    if (bp < 0 || bp > 10000) throw std::invalid_argument("Процент должен быть от 0 до 100%");
    const long double result = static_cast<long double>(value.kopecks_) * bp / 10000;
    if (result > std::numeric_limits<std::int64_t>::max()) throw std::overflow_error("Слишком большая сумма");
    return Price(static_cast<std::int64_t>(std::floor(result + 0.5L)));
}
Price Price::zero() { return Price(0); }
std::int64_t Price::kopecks() const noexcept { return kopecks_; }
std::string Price::toString() const {
    std::ostringstream s;
    s << kopecks_ / 100 << ',' << std::setw(2) << std::setfill('0') << kopecks_ % 100 << " руб.";
    return s.str();
}
Price Price::operator+(const Price& p) const {
    if (p.kopecks_ > std::numeric_limits<std::int64_t>::max() - kopecks_) throw std::overflow_error("Переполнение цены");
    return Price(kopecks_ + p.kopecks_);
}
Price Price::operator-(const Price& p) const {
    if (p.kopecks_ > kopecks_) throw std::invalid_argument("Денежная сумма не может быть отрицательной");
    return Price(kopecks_ - p.kopecks_);
}
Price& Price::operator+=(const Price& p) { return *this = *this + p; }
Price& Price::operator-=(const Price& p) { return *this = *this - p; }
bool Price::operator==(const Price& p) const noexcept { return kopecks_ == p.kopecks_; }
bool Price::operator!=(const Price& p) const noexcept { return !(*this == p); }

Quantity::Quantity(int value) : value_(value) {
    if (value < 0) throw std::invalid_argument("Количество не может быть отрицательным");
}
int Quantity::value() const noexcept { return value_; }
void Quantity::changeBy(int delta) {
    const long long next = static_cast<long long>(value_) + delta;
    if (next < 0) throw std::invalid_argument("Недостаточно товара на складе");
    if (next > std::numeric_limits<int>::max()) throw std::overflow_error("Слишком большое количество");
    value_ = static_cast<int>(next);
}
Weight::Weight(std::int64_t grams) : grams_(grams) { nonNegative(grams, "Масса"); }
Weight Weight::fromKilograms(double kg) {
    if (!std::isfinite(kg) || kg < 0) throw std::invalid_argument("Некорректная масса в килограммах");
    const long double grams = static_cast<long double>(kg) * 1000;
    if (grams > std::numeric_limits<std::int64_t>::max()) throw std::overflow_error("Слишком большая масса");
    return Weight(static_cast<std::int64_t>(std::llround(grams)));
}
std::int64_t Weight::grams() const noexcept { return grams_; }
std::string Weight::toString() const {
    std::ostringstream s;
    s << std::fixed << std::setprecision(3) << static_cast<double>(grams_) / 1000 << " кг";
    return s.str();
}
Weight Weight::operator+(const Weight& w) const {
    if (w.grams_ > std::numeric_limits<std::int64_t>::max() - grams_) throw std::overflow_error("Переполнение массы");
    return Weight(grams_ + w.grams_);
}
Weight Weight::multipliedBy(int n) const {
    if (n < 0) throw std::invalid_argument("Количество не может быть отрицательным");
    if (n && grams_ > std::numeric_limits<std::int64_t>::max() / n) throw std::overflow_error("Переполнение массы");
    return Weight(grams_ * n);
}

// Product and catalog
Product::Product(int id, std::string name, std::string category, Price price, Quantity stock, Weight weight)
    : id_(id), name_(std::move(name)), category_(std::move(category)), price_(price), stock_(stock), unitWeight_(weight) {
    if (id <= 0 || name_.empty() || category_.empty()) throw std::invalid_argument("Некорректные данные товара");
}
int Product::id() const noexcept { return id_; }
const std::string& Product::name() const noexcept { return name_; }
const std::string& Product::category() const noexcept { return category_; }
const Price& Product::price() const noexcept { return price_; }
const Quantity& Product::stock() const noexcept { return stock_; }
const Weight& Product::unitWeight() const noexcept { return unitWeight_; }
void Product::setPrice(const Price& p) { price_ = p; }
void Product::setStock(const Quantity& q) { stock_ = q; }
void Product::changeStock(int d) { stock_.changeBy(d); }
std::string Product::typeName() const { return "Товар"; }
std::unique_ptr<Product> Product::clone() const { return std::make_unique<Product>(*this); }
ElectronicsProduct::ElectronicsProduct(int id, std::string n, Price p, Quantity q, Weight w)
    : Product(id, std::move(n), "Электроника", p, q, w) {}
std::string ElectronicsProduct::typeName() const { return "Электроника"; }
std::unique_ptr<Product> ElectronicsProduct::clone() const { return std::make_unique<ElectronicsProduct>(*this); }
BookProduct::BookProduct(int id, std::string n, Price p, Quantity q, Weight w)
    : Product(id, std::move(n), "Книги", p, q, w) {}
std::string BookProduct::typeName() const { return "Книга"; }
std::unique_ptr<Product> BookProduct::clone() const { return std::make_unique<BookProduct>(*this); }
ProductCatalog::ProductCatalog(const ProductCatalog& other) {
    for (const auto& p : other.products_) products_.emplace(p.first, p.second->clone());
}
ProductCatalog& ProductCatalog::operator=(const ProductCatalog& other) {
    if (this != &other) { ProductCatalog copy(other); products_.swap(copy.products_); }
    return *this;
}
void ProductCatalog::add(std::unique_ptr<Product> p) {
    if (!p) throw std::invalid_argument("Пустой товар");
    const int id = p->id();
    if (products_.count(id)) throw std::invalid_argument("Товар с таким ID уже есть");
    products_.emplace(id, std::move(p));
}
Product* ProductCatalog::find(int id) {
    auto it = products_.find(id); return it == products_.end() ? nullptr : it->second.get();
}
const Product* ProductCatalog::find(int id) const {
    auto it = products_.find(id); return it == products_.end() ? nullptr : it->second.get();
}
std::size_t ProductCatalog::size() const noexcept { return products_.size(); }

std::string regionToString(Region r) {
    switch (r) {
        case Region::SaintPetersburg: return "Санкт-Петербург";
        case Region::Moscow: return "Москва";
        case Region::Other: return "Другой регион РФ";
    }
    return "Неизвестный регион";
}
std::string statusToString(OrderStatus s) {
    switch (s) {
        case OrderStatus::Pending: return "pending";
        case OrderStatus::Paid: return "paid";
        case OrderStatus::Shipped: return "shipped";
        case OrderStatus::Delivered: return "delivered";
        case OrderStatus::Cancelled: return "cancelled";
    }
    return "unknown";
}

// Promotion strategies. Priority fixes the order: discount, cashback, free delivery, gift.
PercentageDiscount::PercentageDiscount(int bp) : basisPoints_(bp) { checkPercent(bp, "Скидка"); }
std::string PercentageDiscount::code() const { return "DISCOUNT"; }
std::string PercentageDiscount::name() const { return "Процентная скидка"; }
int PercentageDiscount::priority() const noexcept { return 10; }
void PercentageDiscount::apply(PricingContext& c) const {
    Price value = Price::percentOf(c.goodsAfterDiscounts, basisPoints_);
    c.goodsAfterDiscounts -= value; c.goodsDiscount += value;
}
CashbackPromotion::CashbackPromotion(int bp) : basisPoints_(bp) { checkPercent(bp, "Cashback"); }
std::string CashbackPromotion::code() const { return "CASHBACK"; }
std::string CashbackPromotion::name() const { return "Cashback"; }
int CashbackPromotion::priority() const noexcept { return 20; }
void CashbackPromotion::apply(PricingContext& c) const { c.cashback += Price::percentOf(c.goodsAfterDiscounts, basisPoints_); }
std::string FreeDeliveryPromotion::code() const { return "FREE_DELIVERY"; }
std::string FreeDeliveryPromotion::name() const { return "Бесплатная доставка"; }
int FreeDeliveryPromotion::priority() const noexcept { return 30; }
void FreeDeliveryPromotion::apply(PricingContext& c) const { c.deliveryCost = Price::zero(); }
GiftPromotion::GiftPromotion(std::string name) : giftName_(std::move(name)) {
    if (giftName_.empty()) throw std::invalid_argument("Название подарка не задано");
}
std::string GiftPromotion::code() const { return "GIFT"; }
std::string GiftPromotion::name() const { return "Подарок"; }
int GiftPromotion::priority() const noexcept { return 40; }
void GiftPromotion::apply(PricingContext& c) const { c.gifts.push_back(giftName_); }

// Order
Price OrderItem::lineTotal() const {
    const auto price = unitPrice.kopecks();
    const int count = quantity.value();
    if (count && price > std::numeric_limits<std::int64_t>::max() / count) throw std::overflow_error("Слишком дорогая строка");
    return Price::fromKopecks(price * count);
}
Weight OrderItem::totalWeight() const { return unitWeight.multipliedBy(quantity.value()); }
Order::Order(std::string id, std::string customer, Region region)
    : id_(std::move(id)), customerId_(std::move(customer)), region_(region) {
    if (id_.empty() || customerId_.empty()) throw std::invalid_argument("ID заказа и клиента обязательны");
}
const std::string& Order::id() const noexcept { return id_; }
const std::string& Order::customerId() const noexcept { return customerId_; }
Region Order::region() const noexcept { return region_; }
OrderStatus Order::status() const noexcept { return status_; }
const std::vector<OrderItem>& Order::items() const noexcept { return items_; }
Weight Order::totalWeight() const { Weight w; for (const auto& i : items_) w = w + i.totalWeight(); return w; }
Price Order::goodsSubtotal() const { Price p; for (const auto& i : items_) p += i.lineTotal(); return p; }
void Order::ensurePending(const std::string& op) const {
    if (status_ != OrderStatus::Pending) throw std::logic_error("Нельзя выполнить '" + op + "' после изменения статуса");
}
void Order::setRegion(Region r) { ensurePending("изменение региона"); region_ = r; }
void Order::addItem(const Product& p, int n) {
    ensurePending("добавление товара");
    if (n <= 0) throw std::invalid_argument("Количество в заказе должно быть положительным");
    items_.push_back({p.id(), p.name(), p.category(), Quantity(n), p.price(), p.unitWeight()});
}
bool Order::removeItem(int id) {
    ensurePending("удаление товара");
    auto old = items_.size();
    items_.erase(std::remove_if(items_.begin(), items_.end(), [id](const auto& i) { return i.productId == id; }), items_.end());
    return items_.size() != old;
}
void Order::setDelivery(std::shared_ptr<const IDelivery> d) {
    ensurePending("выбор доставки");
    if (!d) throw std::invalid_argument("Доставка не задана");
    delivery_ = std::move(d);
}
bool Order::applyPromotion(std::shared_ptr<const IPromotion> p) {
    ensurePending("применение акции");
    if (!p) throw std::invalid_argument("Акция не задана");
    for (const auto& old : promotions_) if (old->code() == p->code()) return false;
    promotions_.push_back(std::move(p));
    std::stable_sort(promotions_.begin(), promotions_.end(), [](const auto& a, const auto& b) { return a->priority() < b->priority(); });
    return true;
}
PricingContext Order::calculate() const {
    if (paidCalculation_) return *paidCalculation_;
    if (!delivery_) throw std::logic_error("Сначала выберите доставку");
    PricingContext c;
    c.goodsSubtotal = c.goodsAfterDiscounts = goodsSubtotal();
    c.deliveryCost = delivery_->getCost(*this);
    for (const auto& p : promotions_) p->apply(c);
    c.total = c.goodsAfterDiscounts + c.deliveryCost;
    return c;
}
Price Order::paidAmount() const noexcept { return paidCalculation_ ? paidCalculation_->total : Price::zero(); }
Price Order::cashbackAmount() const noexcept { return paidCalculation_ ? paidCalculation_->cashback : Price::zero(); }
bool Order::pay() {
    if (status_ != OrderStatus::Pending) return false;
    paidCalculation_ = calculate(); // При ошибке расчёта статус и снимок не меняются.
    changeStatus(OrderStatus::Paid);
    return true;
}
void Order::ship() {
    if (status_ == OrderStatus::Shipped) return;
    if (status_ != OrderStatus::Paid) throw std::logic_error("Отправить можно только оплаченный заказ");
    changeStatus(OrderStatus::Shipped);
}
void Order::deliver() {
    if (status_ == OrderStatus::Delivered) return;
    if (status_ != OrderStatus::Shipped) throw std::logic_error("Доставить можно только отправленный заказ");
    changeStatus(OrderStatus::Delivered);
}
void Order::cancel() {
    if (status_ == OrderStatus::Cancelled) return;
    if (status_ != OrderStatus::Pending && status_ != OrderStatus::Paid) throw std::logic_error("Отмена возможна только до отправки");
    changeStatus(OrderStatus::Cancelled);
}
void Order::changeStatus(OrderStatus next) {
    if (next == status_) return;
    auto old = status_; status_ = next; notifyObservers(old, next);
}
void Order::notifyObservers(OrderStatus old, OrderStatus next) {
    OrderStatusEvent event{id_, customerId_, old, next, paidAmount(), cashbackAmount()};
    auto copy = observers_;
    for (auto* observer : copy)
        if (observer && std::find(observers_.begin(), observers_.end(), observer) != observers_.end()) observer->onOrderStatusChanged(event);
}
bool Order::subscribe(IOrderObserver& o) {
    if (std::find(observers_.begin(), observers_.end(), &o) != observers_.end()) return false;
    observers_.push_back(&o); return true;
}
bool Order::unsubscribe(IOrderObserver& o) {
    auto it = std::find(observers_.begin(), observers_.end(), &o);
    if (it == observers_.end()) return false;
    observers_.erase(it); return true;
}
std::string Order::toString() const {
    std::ostringstream s;
    s << "Заказ " << id_ << " | клиент: " << customerId_ << " | регион: " << regionToString(region_) << " | статус: " << statusToString(status_) << '\n';
    for (const auto& i : items_) s << "  " << i.productName << " x" << i.quantity.value() << " — " << i.lineTotal().toString() << '\n';
    s << "Масса: " << totalWeight().toString() << " | доставка: " << (delivery_ ? delivery_->name() : "не выбрана");
    if (paidCalculation_) s << " | оплачено: " << paidCalculation_->total.toString();
    return s.str();
}

// Delivery strategies
Price CourierDelivery::getCost(const Order& o) const {
    if (!isAvailable(o)) throw std::runtime_error("Курьер недоступен для этого заказа");
    return Price::fromRubles(500);
}
bool CourierDelivery::isAvailable(const Order& o) const {
    return (o.region() == Region::SaintPetersburg || o.region() == Region::Moscow) && o.totalWeight().grams() <= 20000;
}
std::string CourierDelivery::getEstimatedTime() const { return "1–2 дня"; }
std::string CourierDelivery::name() const { return "Курьер"; }
std::string CourierDelivery::cacheIdentity() const { return "courier|tariff-v1"; }
Price PickupDelivery::getCost(const Order& o) const {
    if (!isAvailable(o)) throw std::runtime_error("Самовывоз доступен только в Санкт-Петербурге");
    return Price::zero();
}
bool PickupDelivery::isAvailable(const Order& o) const { return o.region() == Region::SaintPetersburg; }
std::string PickupDelivery::getEstimatedTime() const { return "1–3 дня"; }
std::string PickupDelivery::name() const { return "Самовывоз"; }
std::string PickupDelivery::cacheIdentity() const { return "pickup|tariff-v1"; }
Price PostalDelivery::getCost(const Order& o) const {
    if (!isAvailable(o)) throw std::runtime_error("Почта недоступна: превышен лимит 10 кг");
    return Price::fromRubles(200);
}
bool PostalDelivery::isAvailable(const Order& o) const { return o.totalWeight().grams() <= 10000; }
std::string PostalDelivery::getEstimatedTime() const { return "5–10 дней"; }
std::string PostalDelivery::name() const { return "Почта"; }
std::string PostalDelivery::cacheIdentity() const { return "postal|tariff-v1"; }

// Proxy: availability is checked before cache; key includes strategy, region and mass.
DeliveryProxy::DeliveryProxy(std::shared_ptr<const IDelivery> d, Logger logger)
    : realDelivery_(std::move(d)), logger_(std::move(logger)) {
    if (!realDelivery_) throw std::invalid_argument("Proxy требует реальную доставку");
}
Price DeliveryProxy::getCost(const Order& o) const {
    if (!realDelivery_->isAvailable(o)) {
        log("REFUSAL | " + realDelivery_->name() + " | " + o.id());
        throw std::runtime_error("Доставка недоступна для заказа " + o.id());
    }
    const auto key = makeCacheKey(o);
    auto it = cache_.find(key);
    if (it != cache_.end()) {
        log("CACHE HIT | " + realDelivery_->name() + " | " + o.id());
        return it->second;
    }
    try {
        Price cost = realDelivery_->getCost(o);
        cache_.emplace(key, cost);
        log("CALCULATION | " + realDelivery_->name() + " | " + o.id());
        return cost;
    } catch (const std::exception& e) {
        log("ERROR | " + realDelivery_->name() + " | " + o.id() + " | " + e.what());
        throw;
    }
}
bool DeliveryProxy::isAvailable(const Order& o) const { return realDelivery_->isAvailable(o); }
std::string DeliveryProxy::getEstimatedTime() const { return realDelivery_->getEstimatedTime(); }
std::string DeliveryProxy::name() const { return "Прокси(" + realDelivery_->name() + ")"; }
std::string DeliveryProxy::cacheIdentity() const { return "proxy|" + realDelivery_->cacheIdentity(); }
std::size_t DeliveryProxy::cacheSize() const noexcept { return cache_.size(); }
void DeliveryProxy::clearCache() const { cache_.clear(); }
std::string DeliveryProxy::makeCacheKey(const Order& o) const {
    return cacheIdentity() + "|" + regionCode(o.region()) + "|" + std::to_string(o.totalWeight().grams());
}
void DeliveryProxy::log(const std::string& message) const { if (logger_) logger_(message); }

// OrderManager is also an Observer and owns all created orders.
OrderManager::OrderManager(ProductCatalog& catalog, std::size_t limit)
    : catalog_(catalog), activeLimitPerCustomer_(limit) {
    if (!limit) throw std::invalid_argument("Лимит заказов должен быть положительным");
}
OrderManager::~OrderManager() { for (auto& p : orders_) p.second->unsubscribe(*this); }
std::string OrderManager::createOrder(const std::string& customer, Region region) {
    if (customer.empty()) throw std::invalid_argument("ID клиента не задан");
    if (activeOrdersFor(customer) >= activeLimitPerCustomer_) throw std::runtime_error("Достигнут лимит активных заказов");
    const std::string id = "ORD-" + std::to_string(nextOrderNumber_++);
    auto order = std::make_unique<Order>(id, customer, region);
    order->subscribe(*this);
    orders_.emplace(id, std::move(order));
    return id;
}
Order* OrderManager::findOrder(const std::string& id) {
    auto it = orders_.find(id); return it == orders_.end() ? nullptr : it->second.get();
}
const Order* OrderManager::findOrder(const std::string& id) const {
    auto it = orders_.find(id); return it == orders_.end() ? nullptr : it->second.get();
}
Order& OrderManager::requireOrder(const std::string& id) {
    auto* p = findOrder(id); if (!p) throw std::out_of_range("Заказ не найден: " + id); return *p;
}
const Order& OrderManager::requireOrder(const std::string& id) const {
    auto* p = findOrder(id); if (!p) throw std::out_of_range("Заказ не найден: " + id); return *p;
}
void OrderManager::addItem(const std::string& oid, int pid, int n) {
    auto* p = catalog_.find(pid); if (!p) throw std::out_of_range("Товар не найден: " + std::to_string(pid));
    requireOrder(oid).addItem(*p, n);
}
void OrderManager::removeItem(const std::string& oid, int pid) {
    if (!requireOrder(oid).removeItem(pid)) throw std::out_of_range("Товара нет в заказе");
}
void OrderManager::setDelivery(const std::string& id, std::shared_ptr<const IDelivery> d) { requireOrder(id).setDelivery(std::move(d)); }
void OrderManager::applyPromotion(const std::string& id, std::shared_ptr<const IPromotion> p) { requireOrder(id).applyPromotion(std::move(p)); }
bool OrderManager::payOrder(const std::string& id) { return requireOrder(id).pay(); }
void OrderManager::shipOrder(const std::string& id) { requireOrder(id).ship(); }
void OrderManager::deliverOrder(const std::string& id) { requireOrder(id).deliver(); }
void OrderManager::cancelOrder(const std::string& id) { requireOrder(id).cancel(); }
std::size_t OrderManager::activeOrdersFor(const std::string& customer) const {
    std::size_t count = 0;
    for (const auto& p : orders_) {
        const auto& o = *p.second;
        if (o.customerId() == customer && (o.status() == OrderStatus::Pending || o.status() == OrderStatus::Paid || o.status() == OrderStatus::Shipped)) ++count;
    }
    return count;
}
Price OrderManager::bonusBalance(const std::string& customer) const {
    auto it = bonusBalances_.find(customer); return it == bonusBalances_.end() ? Price::zero() : it->second;
}
OrderStatistics OrderManager::statistics() const {
    OrderStatistics s;
    std::map<std::string, bool> customers;
    s.totalOrders = orders_.size(); s.grossTurnover = grossTurnover_; s.refunds = refunds_; s.netTurnover = grossTurnover_ - refunds_;
    for (const auto& p : orders_) {
        const auto& o = *p.second; customers.emplace(o.customerId(), true);
        if (o.status() == OrderStatus::Pending || o.status() == OrderStatus::Paid || o.status() == OrderStatus::Shipped) ++s.activeOrders;
    }
    s.uniqueCustomers = customers.size(); return s;
}
void OrderManager::onOrderStatusChanged(const OrderStatusEvent& e) {
    if (e.oldStatus == OrderStatus::Pending && e.newStatus == OrderStatus::Paid) {
        grossTurnover_ += e.paidAmount; bonusBalances_[e.customerId] += e.cashbackAmount;
    } else if (e.oldStatus == OrderStatus::Paid && e.newStatus == OrderStatus::Cancelled) {
        refunds_ += e.paidAmount;
        auto it = bonusBalances_.find(e.customerId);
        if (it != bonusBalances_.end()) it->second -= e.cashbackAmount;
    }
}
