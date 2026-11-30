#include "shop.h"

#include <algorithm>
#include <cmath>
#include <iomanip>
#include <limits>
#include <sstream>
#include <stdexcept>
#include <utility>

namespace {

void checkNonNegative(std::int64_t value, const std::string& fieldName) {
    if (value < 0) {
        throw std::invalid_argument(fieldName + " не может быть отрицательным");
    }
}

std::string regionCode(Region region) {
    switch (region) {
        case Region::SaintPetersburg: return "SPB";
        case Region::Moscow: return "MOSCOW";
        case Region::Other: return "OTHER";
    }
    return "UNKNOWN";
}

} // namespace

// -------------------- Price --------------------

Price::Price(std::int64_t kopecks) : kopecks_(kopecks) {
    checkNonNegative(kopecks_, "Цена");
}

Price Price::fromKopecks(std::int64_t value) {
    return Price(value);
}

Price Price::fromRubles(double value) {
    if (!std::isfinite(value) || value < 0.0) {
        throw std::invalid_argument("Цена в рублях должна быть неотрицательным числом");
    }
    const long double kopecks = static_cast<long double>(value) * 100.0L;
    if (kopecks > static_cast<long double>(std::numeric_limits<std::int64_t>::max())) {
        throw std::overflow_error("Слишком большая денежная сумма");
    }
    return Price(static_cast<std::int64_t>(std::llround(kopecks)));
}

Price Price::zero() {
    return Price(0);
}

Price Price::percentOf(const Price& value, int basisPoints) {
    if (basisPoints < 0 || basisPoints > 10000) {
        throw std::invalid_argument("Процент должен находиться в диапазоне от 0 до 100%");
    }
    // Округление до копейки по математическому правилу: половина копейки вверх.
    const long double result = static_cast<long double>(value.kopecks_) * basisPoints / 10000.0L;
    if (result > static_cast<long double>(std::numeric_limits<std::int64_t>::max())) {
        throw std::overflow_error("Слишком большая процентная сумма");
    }
    return Price(static_cast<std::int64_t>(std::floor(result + 0.5L)));
}

std::int64_t Price::kopecks() const noexcept {
    return kopecks_;
}

std::string Price::toString() const {
    const std::int64_t rubles = kopecks_ / 100;
    const std::int64_t kopecks = kopecks_ % 100;
    std::ostringstream out;
    out << rubles << ',' << std::setw(2) << std::setfill('0') << kopecks << " руб.";
    return out.str();
}

Price Price::operator+(const Price& other) const {
    if (other.kopecks_ > std::numeric_limits<std::int64_t>::max() - kopecks_) {
        throw std::overflow_error("Переполнение при сложении денежных сумм");
    }
    return Price(kopecks_ + other.kopecks_);
}

Price Price::operator-(const Price& other) const {
    if (other.kopecks_ > kopecks_) {
        throw std::invalid_argument("Денежная сумма не может стать отрицательной");
    }
    return Price(kopecks_ - other.kopecks_);
}

Price& Price::operator+=(const Price& other) {
    *this = *this + other;
    return *this;
}

Price& Price::operator-=(const Price& other) {
    *this = *this - other;
    return *this;
}

bool Price::operator==(const Price& other) const noexcept {
    return kopecks_ == other.kopecks_;
}

bool Price::operator!=(const Price& other) const noexcept {
    return !(*this == other);
}

// -------------------- Quantity and Weight --------------------

Quantity::Quantity(int value) : value_(value) {
    if (value_ < 0) {
        throw std::invalid_argument("Количество не может быть отрицательным");
    }
}

int Quantity::value() const noexcept {
    return value_;
}

void Quantity::changeBy(int delta) {
    const long long newValue = static_cast<long long>(value_) + delta;
    if (newValue < 0) {
        throw std::invalid_argument("На складе недостаточно товара");
    }
    if (newValue > std::numeric_limits<int>::max()) {
        throw std::overflow_error("Слишком большое количество товара");
    }
    value_ = static_cast<int>(newValue);
}

Weight::Weight(std::int64_t grams) : grams_(grams) {
    checkNonNegative(grams_, "Масса");
}

Weight Weight::fromKilograms(double kilograms) {
    if (!std::isfinite(kilograms) || kilograms < 0.0) {
        throw std::invalid_argument("Масса в килограммах должна быть неотрицательной");
    }
    const long double grams = static_cast<long double>(kilograms) * 1000.0L;
    if (grams > static_cast<long double>(std::numeric_limits<std::int64_t>::max())) {
        throw std::overflow_error("Слишком большая масса");
    }
    return Weight(static_cast<std::int64_t>(std::llround(grams)));
}

std::int64_t Weight::grams() const noexcept {
    return grams_;
}

std::string Weight::toString() const {
    std::ostringstream out;
    out << std::fixed << std::setprecision(3)
        << static_cast<double>(grams_) / 1000.0 << " кг";
    return out.str();
}

Weight Weight::operator+(const Weight& other) const {
    if (other.grams_ > std::numeric_limits<std::int64_t>::max() - grams_) {
        throw std::overflow_error("Переполнение при сложении массы");
    }
    return Weight(grams_ + other.grams_);
}

Weight Weight::multipliedBy(int quantity) const {
    if (quantity < 0) {
        throw std::invalid_argument("Множитель массы не может быть отрицательным");
    }
    if (quantity != 0 && grams_ > std::numeric_limits<std::int64_t>::max() / quantity) {
        throw std::overflow_error("Переполнение при расчёте массы заказа");
    }
    return Weight(grams_ * quantity);
}

// -------------------- Product hierarchy and catalog --------------------

Product::Product(int id, std::string name, std::string category,
                 Price price, Quantity stock, Weight unitWeight)
    : id_(id), name_(std::move(name)), category_(std::move(category)),
      price_(price), stock_(stock), unitWeight_(unitWeight) {
    if (id_ <= 0) {
        throw std::invalid_argument("ID товара должен быть положительным");
    }
    if (name_.empty() || category_.empty()) {
        throw std::invalid_argument("Название и категория товара не должны быть пустыми");
    }
}

int Product::id() const noexcept { return id_; }
const std::string& Product::name() const noexcept { return name_; }
const std::string& Product::category() const noexcept { return category_; }
const Price& Product::price() const noexcept { return price_; }
const Quantity& Product::stock() const noexcept { return stock_; }
const Weight& Product::unitWeight() const noexcept { return unitWeight_; }

void Product::setPrice(const Price& price) { price_ = price; }
void Product::setStock(const Quantity& stock) { stock_ = stock; }
void Product::changeStock(int delta) { stock_.changeBy(delta); }
std::string Product::typeName() const { return "Товар"; }
std::unique_ptr<Product> Product::clone() const { return std::make_unique<Product>(*this); }

ElectronicsProduct::ElectronicsProduct(int id, std::string name, Price price,
                                       Quantity stock, Weight unitWeight)
    : Product(id, std::move(name), "Электроника", price, stock, unitWeight) {}

std::string ElectronicsProduct::typeName() const { return "Электроника"; }
std::unique_ptr<Product> ElectronicsProduct::clone() const {
    return std::make_unique<ElectronicsProduct>(*this);
}

BookProduct::BookProduct(int id, std::string name, Price price,
                         Quantity stock, Weight unitWeight)
    : Product(id, std::move(name), "Книги", price, stock, unitWeight) {}

std::string BookProduct::typeName() const { return "Книга"; }
std::unique_ptr<Product> BookProduct::clone() const {
    return std::make_unique<BookProduct>(*this);
}

ProductCatalog::ProductCatalog(const ProductCatalog& other) {
    for (const auto& entry : other.products_) {
        products_.emplace(entry.first, entry.second->clone());
    }
}

ProductCatalog& ProductCatalog::operator=(const ProductCatalog& other) {
    if (this != &other) {
        ProductCatalog copy(other);
        products_.swap(copy.products_);
    }
    return *this;
}

void ProductCatalog::add(std::unique_ptr<Product> product) {
    if (!product) {
        throw std::invalid_argument("Нельзя добавить пустой указатель на товар");
    }
    const int productId = product->id();
    if (products_.find(productId) != products_.end()) {
        throw std::invalid_argument("Товар с таким ID уже существует");
    }
    products_.emplace(productId, std::move(product));
}

Product* ProductCatalog::find(int productId) {
    const auto it = products_.find(productId);
    return it == products_.end() ? nullptr : it->second.get();
}

const Product* ProductCatalog::find(int productId) const {
    const auto it = products_.find(productId);
    return it == products_.end() ? nullptr : it->second.get();
}

std::size_t ProductCatalog::size() const noexcept { return products_.size(); }

// -------------------- Enums --------------------

std::string regionToString(Region region) {
    switch (region) {
        case Region::SaintPetersburg: return "Санкт-Петербург";
        case Region::Moscow: return "Москва";
        case Region::Other: return "Другой регион РФ";
    }
    return "Неизвестный регион";
}

std::string statusToString(OrderStatus status) {
    switch (status) {
        case OrderStatus::Pending: return "pending (ожидает оплаты)";
        case OrderStatus::Paid: return "paid (оплачен)";
        case OrderStatus::Shipped: return "shipped (отправлен)";
        case OrderStatus::Delivered: return "delivered (доставлен)";
        case OrderStatus::Cancelled: return "cancelled (отменён)";
    }
    return "неизвестный статус";
}

// -------------------- Promotion strategies --------------------

PercentageDiscount::PercentageDiscount(int basisPoints) : basisPoints_(basisPoints) {
    if (basisPoints_ <= 0 || basisPoints_ > 10000) {
        throw std::invalid_argument("Процентная скидка должна быть больше 0 и не больше 100%");
    }
}

std::string PercentageDiscount::code() const { return "PERCENTAGE_DISCOUNT"; }
std::string PercentageDiscount::name() const { return "Процентная скидка"; }
int PercentageDiscount::priority() const noexcept { return 10; }

void PercentageDiscount::apply(PricingContext& context) const {
    const Price discount = Price::percentOf(context.goodsAfterDiscounts, basisPoints_);
    context.goodsAfterDiscounts -= discount;
    context.goodsDiscount += discount;
}

CashbackPromotion::CashbackPromotion(int basisPoints) : basisPoints_(basisPoints) {
    if (basisPoints_ <= 0 || basisPoints_ > 10000) {
        throw std::invalid_argument("Cashback должен быть больше 0 и не больше 100%");
    }
}

std::string CashbackPromotion::code() const { return "CASHBACK"; }
std::string CashbackPromotion::name() const { return "Cashback"; }
int CashbackPromotion::priority() const noexcept { return 20; }

void CashbackPromotion::apply(PricingContext& context) const {
    // Бонус начисляется после процентной скидки, но не уменьшает сумму оплаты.
    context.cashback += Price::percentOf(context.goodsAfterDiscounts, basisPoints_);
}

std::string FreeDeliveryPromotion::code() const { return "FREE_DELIVERY"; }
std::string FreeDeliveryPromotion::name() const { return "Бесплатная доставка"; }
int FreeDeliveryPromotion::priority() const noexcept { return 30; }
void FreeDeliveryPromotion::apply(PricingContext& context) const {
    context.deliveryCost = Price::zero();
}

GiftPromotion::GiftPromotion(std::string giftName) : giftName_(std::move(giftName)) {
    if (giftName_.empty()) {
        throw std::invalid_argument("Название подарка не должно быть пустым");
    }
}

std::string GiftPromotion::code() const { return "GIFT"; }
std::string GiftPromotion::name() const { return "Подарок"; }
int GiftPromotion::priority() const noexcept { return 40; }
void GiftPromotion::apply(PricingContext& context) const {
    context.gifts.push_back(giftName_ + " (0 руб.)");
}

// -------------------- Order --------------------

Price OrderItem::lineTotal() const {
    const long double amount = static_cast<long double>(unitPrice.kopecks()) * quantity.value();
    if (amount > static_cast<long double>(std::numeric_limits<std::int64_t>::max())) {
        throw std::overflow_error("Слишком большая сумма строки заказа");
    }
    return Price::fromKopecks(static_cast<std::int64_t>(amount));
}

Weight OrderItem::totalWeight() const {
    return unitWeight.multipliedBy(quantity.value());
}

Order::Order(std::string id, std::string customerId, Region region)
    : id_(std::move(id)), customerId_(std::move(customerId)), region_(region) {
    if (id_.empty() || customerId_.empty()) {
        throw std::invalid_argument("ID заказа и ID клиента не должны быть пустыми");
    }
}

const std::string& Order::id() const noexcept { return id_; }
const std::string& Order::customerId() const noexcept { return customerId_; }
Region Order::region() const noexcept { return region_; }
OrderStatus Order::status() const noexcept { return status_; }
const std::vector<OrderItem>& Order::items() const noexcept { return items_; }

Weight Order::totalWeight() const {
    Weight result;
    for (const OrderItem& item : items_) {
        result = result + item.totalWeight();
    }
    return result;
}

Price Order::goodsSubtotal() const {
    Price result;
    for (const OrderItem& item : items_) {
        result += item.lineTotal();
    }
    return result;
}

void Order::ensurePending(const std::string& operation) const {
    if (status_ != OrderStatus::Pending) {
        throw std::logic_error("Нельзя выполнить операцию '" + operation +
                               "': заказ уже не находится в статусе pending");
    }
}

void Order::setRegion(Region region) {
    ensurePending("изменение региона");
    region_ = region;
}

void Order::addItem(const Product& product, int quantity) {
    ensurePending("добавление товара");
    if (quantity <= 0) {
        throw std::invalid_argument("Количество в строке заказа должно быть положительным");
    }
    // В строку копируются цена и масса на момент добавления. Остаток склада не меняется.
    items_.push_back(OrderItem{product.id(), product.name(), product.category(),
                               Quantity(quantity), product.price(), product.unitWeight()});
}

bool Order::removeItem(int productId) {
    ensurePending("удаление товара");
    const auto oldSize = items_.size();
    items_.erase(std::remove_if(items_.begin(), items_.end(),
                                [productId](const OrderItem& item) {
                                    return item.productId == productId;
                                }),
                 items_.end());
    return items_.size() != oldSize;
}

void Order::setDelivery(std::shared_ptr<const IDelivery> delivery) {
    ensurePending("изменение доставки");
    if (!delivery) {
        throw std::invalid_argument("Способ доставки не задан");
    }
    delivery_ = std::move(delivery);
}

bool Order::applyPromotion(std::shared_ptr<const IPromotion> promotion) {
    ensurePending("применение акции");
    if (!promotion) {
        throw std::invalid_argument("Акция не задана");
    }
    const auto duplicate = std::find_if(promotions_.begin(), promotions_.end(),
                                        [&promotion](const auto& current) {
                                            return current->code() == promotion->code();
                                        });
    if (duplicate != promotions_.end()) {
        return false;
    }
    promotions_.push_back(std::move(promotion));
    std::stable_sort(promotions_.begin(), promotions_.end(),
                     [](const auto& left, const auto& right) {
                         return left->priority() < right->priority();
                     });
    return true;
}

PricingContext Order::calculate() const {
    if (paidCalculation_) {
        return *paidCalculation_;
    }
    if (!delivery_) {
        throw std::logic_error("Для расчёта заказа необходимо выбрать доставку");
    }

    PricingContext result;
    result.goodsSubtotal = goodsSubtotal();
    result.goodsAfterDiscounts = result.goodsSubtotal;
    result.deliveryCost = delivery_->getCost(*this);

    // Акции выполняются в фиксированном порядке: скидка -> cashback -> доставка -> подарок.
    for (const auto& promotion : promotions_) {
        promotion->apply(result);
    }
    result.total = result.goodsAfterDiscounts + result.deliveryCost;
    return result;
}

Price Order::paidAmount() const noexcept {
    return paidCalculation_ ? paidCalculation_->total : Price::zero();
}

Price Order::cashbackAmount() const noexcept {
    return paidCalculation_ ? paidCalculation_->cashback : Price::zero();
}

bool Order::pay() {
    if (status_ == OrderStatus::Paid || status_ == OrderStatus::Shipped ||
        status_ == OrderStatus::Delivered) {
        return false;
    }
    ensurePending("оплата");
    // Снимок расчёта сохраняется до уведомления Observer. При ошибке доставки статус не меняется.
    paidCalculation_ = calculate();
    changeStatus(OrderStatus::Paid);
    return true;
}

void Order::ship() {
    if (status_ == OrderStatus::Shipped) {
        return;
    }
    if (status_ != OrderStatus::Paid) {
        throw std::logic_error("Отправить можно только оплаченный заказ");
    }
    changeStatus(OrderStatus::Shipped);
}

void Order::deliver() {
    if (status_ == OrderStatus::Delivered) {
        return;
    }
    if (status_ != OrderStatus::Shipped) {
        throw std::logic_error("Доставить можно только отправленный заказ");
    }
    changeStatus(OrderStatus::Delivered);
}

void Order::cancel() {
    if (status_ == OrderStatus::Cancelled) {
        return;
    }
    if (status_ != OrderStatus::Pending && status_ != OrderStatus::Paid) {
        throw std::logic_error("Отменить заказ можно только до отправки");
    }
    changeStatus(OrderStatus::Cancelled);
}

void Order::changeStatus(OrderStatus newStatus) {
    if (status_ == newStatus) {
        return;
    }
    const OrderStatus oldStatus = status_;
    status_ = newStatus;
    notifyObservers(oldStatus, newStatus);
}

void Order::notifyObservers(OrderStatus oldStatus, OrderStatus newStatus) {
    const OrderStatusEvent event{id_, customerId_, oldStatus, newStatus,
                                 paidAmount(), cashbackAmount()};
    const std::vector<IOrderObserver*> observersCopy = observers_;
    for (IOrderObserver* observer : observersCopy) {
        if (observer && std::find(observers_.begin(), observers_.end(), observer) != observers_.end()) {
            observer->onOrderStatusChanged(event);
        }
    }
}

bool Order::subscribe(IOrderObserver& observer) {
    if (std::find(observers_.begin(), observers_.end(), &observer) != observers_.end()) {
        return false;
    }
    observers_.push_back(&observer);
    return true;
}

bool Order::unsubscribe(IOrderObserver& observer) {
    const auto it = std::find(observers_.begin(), observers_.end(), &observer);
    if (it == observers_.end()) {
        return false;
    }
    observers_.erase(it);
    return true;
}

std::string Order::toString() const {
    std::ostringstream out;
    out << "Заказ " << id_ << " | клиент: " << customerId_
        << " | регион: " << regionToString(region_)
        << " | статус: " << statusToString(status_) << '\n';
    out << "Позиции:\n";
    if (items_.empty()) {
        out << "  (нет)\n";
    } else {
        for (const OrderItem& item : items_) {
            out << "  " << item.productName << " x" << item.quantity.value()
                << " — " << item.lineTotal().toString()
                << ", масса " << item.totalWeight().toString() << '\n';
        }
    }
    out << "Общая масса: " << totalWeight().toString() << '\n';
    out << "Доставка: " << (delivery_ ? delivery_->name() : "не выбрана") << '\n';
    if (paidCalculation_) {
        out << "Зафиксированная сумма: " << paidCalculation_->total.toString() << '\n';
    }
    return out.str();
}

// -------------------- Delivery strategies --------------------

Price CourierDelivery::getCost(const Order& order) const {
    if (!isAvailable(order)) {
        throw std::runtime_error("Курьерская доставка недоступна для данного заказа");
    }
    return Price::fromRubles(500);
}

bool CourierDelivery::isAvailable(const Order& order) const {
    const bool regionSupported = order.region() == Region::SaintPetersburg ||
                                 order.region() == Region::Moscow;
    return regionSupported && order.totalWeight().grams() <= 20000;
}

std::string CourierDelivery::getEstimatedTime() const { return "1–2 дня"; }
std::string CourierDelivery::name() const { return "Курьер"; }
std::string CourierDelivery::cacheIdentity() const { return "courier|tariff-v1"; }

Price PickupDelivery::getCost(const Order& order) const {
    if (!isAvailable(order)) {
        throw std::runtime_error("Самовывоз доступен только в Санкт-Петербурге");
    }
    return Price::zero();
}

bool PickupDelivery::isAvailable(const Order& order) const {
    return order.region() == Region::SaintPetersburg;
}

std::string PickupDelivery::getEstimatedTime() const { return "1–3 дня"; }
std::string PickupDelivery::name() const { return "Самовывоз"; }
std::string PickupDelivery::cacheIdentity() const { return "pickup|tariff-v1"; }

Price PostalDelivery::getCost(const Order& order) const {
    if (!isAvailable(order)) {
        throw std::runtime_error("Почтовая доставка недоступна: масса превышает 10 кг");
    }
    return Price::fromRubles(200);
}

bool PostalDelivery::isAvailable(const Order& order) const {
    return order.totalWeight().grams() <= 10000;
}

std::string PostalDelivery::getEstimatedTime() const { return "5–10 дней"; }
std::string PostalDelivery::name() const { return "Почта"; }
std::string PostalDelivery::cacheIdentity() const { return "postal|tariff-v1"; }

// -------------------- Delivery Proxy --------------------

DeliveryProxy::DeliveryProxy(std::shared_ptr<const IDelivery> realDelivery, Logger logger)
    : realDelivery_(std::move(realDelivery)), logger_(std::move(logger)) {
    if (!realDelivery_) {
        throw std::invalid_argument("DeliveryProxy должен оборачивать реальную доставку");
    }
}

Price DeliveryProxy::getCost(const Order& order) const {
    // Проверка выполняется до обращения к кешу: недоступная доставка не выдаёт старую цену.
    if (!realDelivery_->isAvailable(order)) {
        writeLog("REFUSAL | " + realDelivery_->name() + " | заказ " + order.id() +
                 " | регион: " + regionToString(order.region()) +
                 " | масса: " + order.totalWeight().toString());
        throw std::runtime_error("Выбранный способ доставки недоступен для заказа " + order.id());
    }

    const std::string key = makeCacheKey(order);
    const auto cached = cache_.find(key);
    if (cached != cache_.end()) {
        writeLog("CACHE HIT | " + realDelivery_->name() + " | заказ " + order.id() +
                 " | стоимость: " + cached->second.toString());
        return cached->second;
    }

    try {
        const Price cost = realDelivery_->getCost(order);
        cache_.emplace(key, cost);
        writeLog("CALCULATION | " + realDelivery_->name() + " | заказ " + order.id() +
                 " | стоимость: " + cost.toString());
        return cost;
    } catch (const std::exception& error) {
        writeLog("ERROR | " + realDelivery_->name() + " | заказ " + order.id() +
                 " | " + error.what());
        throw;
    }
}

bool DeliveryProxy::isAvailable(const Order& order) const {
    return realDelivery_->isAvailable(order);
}

std::string DeliveryProxy::getEstimatedTime() const {
    return realDelivery_->getEstimatedTime();
}

std::string DeliveryProxy::name() const {
    return "Прокси(" + realDelivery_->name() + ")";
}

std::string DeliveryProxy::cacheIdentity() const {
    return "proxy|" + realDelivery_->cacheIdentity();
}

std::size_t DeliveryProxy::cacheSize() const noexcept { return cache_.size(); }
void DeliveryProxy::clearCache() const { cache_.clear(); }

std::string DeliveryProxy::makeCacheKey(const Order& order) const {
    // Все параметры, влияющие на тариф: стратегия/версия тарифа, регион и масса.
    return cacheIdentity() + "|region=" + regionCode(order.region()) +
           "|grams=" + std::to_string(order.totalWeight().grams());
}

void DeliveryProxy::writeLog(const std::string& message) const {
    if (logger_) {
        logger_(message);
    }
}

// -------------------- OrderManager / Observer --------------------

OrderManager::OrderManager(ProductCatalog& catalog, std::size_t activeLimitPerCustomer)
    : catalog_(catalog), activeLimitPerCustomer_(activeLimitPerCustomer) {
    if (activeLimitPerCustomer_ == 0) {
        throw std::invalid_argument("Лимит активных заказов должен быть положительным");
    }
}

OrderManager::~OrderManager() {
    for (auto& entry : orders_) {
        entry.second->unsubscribe(*this);
    }
}

std::string OrderManager::createOrder(const std::string& customerId, Region region) {
    if (customerId.empty()) {
        throw std::invalid_argument("ID клиента не должен быть пустым");
    }
    if (activeOrdersFor(customerId) >= activeLimitPerCustomer_) {
        throw std::runtime_error("Достигнут лимит активных заказов для клиента " + customerId);
    }

    const std::string orderId = "ORD-" + std::to_string(nextOrderNumber_++);
    auto order = std::make_unique<Order>(orderId, customerId, region);
    order->subscribe(*this);
    orders_.emplace(orderId, std::move(order));
    return orderId;
}

Order* OrderManager::findOrder(const std::string& orderId) {
    const auto it = orders_.find(orderId);
    return it == orders_.end() ? nullptr : it->second.get();
}

const Order* OrderManager::findOrder(const std::string& orderId) const {
    const auto it = orders_.find(orderId);
    return it == orders_.end() ? nullptr : it->second.get();
}

Order& OrderManager::requireOrder(const std::string& orderId) {
    Order* order = findOrder(orderId);
    if (!order) {
        throw std::out_of_range("Заказ не найден: " + orderId);
    }
    return *order;
}

const Order& OrderManager::requireOrder(const std::string& orderId) const {
    const Order* order = findOrder(orderId);
    if (!order) {
        throw std::out_of_range("Заказ не найден: " + orderId);
    }
    return *order;
}

void OrderManager::addItem(const std::string& orderId, int productId, int quantity) {
    Product* product = catalog_.find(productId);
    if (!product) {
        throw std::out_of_range("Товар не найден: " + std::to_string(productId));
    }
    requireOrder(orderId).addItem(*product, quantity);
}

void OrderManager::removeItem(const std::string& orderId, int productId) {
    if (!requireOrder(orderId).removeItem(productId)) {
        throw std::out_of_range("В заказе нет товара с ID " + std::to_string(productId));
    }
}

void OrderManager::setDelivery(const std::string& orderId,
                               std::shared_ptr<const IDelivery> delivery) {
    requireOrder(orderId).setDelivery(std::move(delivery));
}

void OrderManager::applyPromotion(const std::string& orderId,
                                  std::shared_ptr<const IPromotion> promotion) {
    requireOrder(orderId).applyPromotion(std::move(promotion));
}

bool OrderManager::payOrder(const std::string& orderId) {
    return requireOrder(orderId).pay();
}

void OrderManager::shipOrder(const std::string& orderId) {
    requireOrder(orderId).ship();
}

void OrderManager::deliverOrder(const std::string& orderId) {
    requireOrder(orderId).deliver();
}

void OrderManager::cancelOrder(const std::string& orderId) {
    requireOrder(orderId).cancel();
}

std::size_t OrderManager::activeOrdersFor(const std::string& customerId) const {
    std::size_t count = 0;
    for (const auto& entry : orders_) {
        const Order& order = *entry.second;
        if (order.customerId() == customerId &&
            (order.status() == OrderStatus::Pending ||
             order.status() == OrderStatus::Paid ||
             order.status() == OrderStatus::Shipped)) {
            ++count;
        }
    }
    return count;
}

Price OrderManager::bonusBalance(const std::string& customerId) const {
    const auto it = bonusBalances_.find(customerId);
    return it == bonusBalances_.end() ? Price::zero() : it->second;
}

OrderStatistics OrderManager::statistics() const {
    OrderStatistics result;
    std::map<std::string, bool> customers;
    result.totalOrders = orders_.size();
    result.grossTurnover = grossTurnover_;
    result.refunds = refunds_;
    result.netTurnover = grossTurnover_ - refunds_;

    for (const auto& entry : orders_) {
        const Order& order = *entry.second;
        customers.emplace(order.customerId(), true);
        if (order.status() == OrderStatus::Pending ||
            order.status() == OrderStatus::Paid ||
            order.status() == OrderStatus::Shipped) {
            ++result.activeOrders;
        }
    }
    result.uniqueCustomers = customers.size();
    return result;
}

void OrderManager::onOrderStatusChanged(const OrderStatusEvent& event) {
    if (event.oldStatus == OrderStatus::Pending && event.newStatus == OrderStatus::Paid) {
        grossTurnover_ += event.paidAmount;
        bonusBalances_[event.customerId] += event.cashbackAmount;
    } else if (event.oldStatus == OrderStatus::Paid &&
               event.newStatus == OrderStatus::Cancelled) {
        refunds_ += event.paidAmount;
        auto it = bonusBalances_.find(event.customerId);
        if (it != bonusBalances_.end()) {
            it->second -= event.cashbackAmount;
        }
    }
}
