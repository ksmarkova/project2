#include "shop.h"

#include <iostream>
#include <stdexcept>
#include <string>
#include <vector>

namespace {
void check(bool ok, const std::string& message) {
    if (!ok) throw std::runtime_error("Проверка не пройдена: " + message);
    std::cout << "[OK] " << message << '\n';
}
void show(const std::string& title, const PricingContext& c) {
    std::cout << "\n" << title << ": товары " << c.goodsSubtotal.toString()
              << ", скидка " << c.goodsDiscount.toString()
              << ", доставка " << c.deliveryCost.toString()
              << ", cashback " << c.cashback.toString()
              << ", итого " << c.total.toString() << '\n';
    for (const auto& gift : c.gifts) std::cout << "Подарок: " << gift << '\n';
}
class ConsoleObserver final : public IOrderObserver {
public:
    void onOrderStatusChanged(const OrderStatusEvent& e) override {
        ++calls;
        std::cout << "[OBSERVER] " << e.orderId << ": " << statusToString(e.oldStatus)
                  << " -> " << statusToString(e.newStatus) << '\n';
    }
    int calls = 0;
};
}

int main() {
    try {
        std::cout << "Лабораторная работа №2 — Магазин и склад (C++17)\n\n";

        // 1. Каталог товаров. Строка заказа позже сохранит собственный снимок цены и массы.
        ProductCatalog catalog;
        catalog.add(std::make_unique<ElectronicsProduct>(1, "Ноутбук", Price::fromRubles(75000), Quantity(8), Weight::fromKilograms(2.5)));
        catalog.add(std::make_unique<ElectronicsProduct>(2, "Мышь", Price::fromRubles(2500), Quantity(40), Weight::fromKilograms(0.2)));
        catalog.add(std::make_unique<BookProduct>(3, "Книга по C++", Price::fromRubles(1200), Quantity(25), Weight::fromKilograms(0.5)));
        catalog.add(std::make_unique<Product>(4, "Гантель", "Спорт", Price::fromRubles(1800), Quantity(10), Weight::fromKilograms(11)));
        catalog.add(std::make_unique<Product>(5, "Тренажёр", "Спорт", Price::fromRubles(12000), Quantity(2), Weight::fromKilograms(21)));
        ProductCatalog copiedCatalog = catalog;
        copiedCatalog.find(2)->setPrice(Price::fromRubles(1));
        check(catalog.find(2)->price() == Price::fromRubles(2500), "копия каталога независима от оригинала");

        std::vector<std::string> log;
        auto logger = [&log](const std::string& text) { log.push_back(text); std::cout << "[DELIVERY] " << text << '\n'; };
        auto courier = std::make_shared<DeliveryProxy>(std::make_shared<CourierDelivery>(), logger);
        auto pickup = std::make_shared<DeliveryProxy>(std::make_shared<PickupDelivery>(), logger);
        auto postal = std::make_shared<DeliveryProxy>(std::make_shared<PostalDelivery>(), logger);
        OrderManager manager(catalog, 5);

        // 2. Три доставки, повторный запрос, изменение кеш-ключа и отказы.
        auto courierId = manager.createOrder("courier-client", Region::SaintPetersburg);
        manager.addItem(courierId, 1, 1);
        manager.setDelivery(courierId, courier);
        Order* courierOrder = manager.findOrder(courierId);
        check(courier->isAvailable(*courierOrder), "курьер доступен до 20 кг в Санкт-Петербурге");
        check(courier->getCost(*courierOrder) == Price::fromRubles(500), "курьер стоит 500 рублей");
        courier->getCost(*courierOrder);
        manager.addItem(courierId, 2, 1);
        courier->getCost(*courierOrder);
        check(courier->cacheSize() >= 2, "изменение массы создаёт новый ключ кеша");

        auto pickupId = manager.createOrder("pickup-client", Region::SaintPetersburg);
        manager.addItem(pickupId, 3, 1);
        manager.setDelivery(pickupId, pickup);
        check(pickup->getCost(*manager.findOrder(pickupId)) == Price::zero(), "самовывоз стоит 0 рублей");

        auto postalId = manager.createOrder("postal-client", Region::Other);
        manager.addItem(postalId, 2, 2);
        manager.setDelivery(postalId, postal);
        check(postal->getCost(*manager.findOrder(postalId)) == Price::fromRubles(200), "почта стоит 200 рублей и доступна до 10 кг");
        std::cout << "Сроки: курьер " << courier->getEstimatedTime() << ", самовывоз "
                  << pickup->getEstimatedTime() << ", почта " << postal->getEstimatedTime() << '\n';

        auto wrongRegion = manager.createOrder("wrong-region", Region::Other);
        manager.addItem(wrongRegion, 3, 1);
        manager.setDelivery(wrongRegion, courier);
        bool regionDenied = false;
        try { courier->getCost(*manager.findOrder(wrongRegion)); }
        catch (const std::runtime_error&) { regionDenied = true; }
        bool paymentDenied = false;
        try { manager.payOrder(wrongRegion); }
        catch (const std::runtime_error&) { paymentDenied = true; }
        check(regionDenied && paymentDenied && manager.findOrder(wrongRegion)->status() == OrderStatus::Pending,
              "отказ по региону не меняет заказ и не завершает оплату");

        auto heavyPost = manager.createOrder("heavy-post", Region::Moscow);
        manager.addItem(heavyPost, 4, 1);
        manager.setDelivery(heavyPost, postal);
        bool weightDenied = false;
        try { postal->getCost(*manager.findOrder(heavyPost)); }
        catch (const std::runtime_error&) { weightDenied = true; }
        check(weightDenied, "почта отказывает при массе более 10 кг");

        auto heavyCourier = manager.createOrder("heavy-courier", Region::Moscow);
        manager.addItem(heavyCourier, 5, 1);
        manager.setDelivery(heavyCourier, courier);
        check(!courier->isAvailable(*manager.findOrder(heavyCourier)), "курьер отказывает при массе более 20 кг");

        // 3. Четыре независимые акции и их совместная работа в порядке приоритетов.
        auto discountId = manager.createOrder("discount", Region::SaintPetersburg);
        manager.addItem(discountId, 2, 1);
        manager.setDelivery(discountId, pickup);
        manager.applyPromotion(discountId, std::make_shared<PercentageDiscount>(1000));
        show("Скидка 10%", manager.findOrder(discountId)->calculate());

        auto cashbackId = manager.createOrder("cashback", Region::SaintPetersburg);
        manager.addItem(cashbackId, 2, 1);
        manager.setDelivery(cashbackId, pickup);
        manager.applyPromotion(cashbackId, std::make_shared<CashbackPromotion>(500));
        auto cashbackResult = manager.findOrder(cashbackId)->calculate();
        check(cashbackResult.total == Price::fromRubles(2500) && cashbackResult.cashback == Price::fromRubles(125), "cashback не уменьшает сумму оплаты");
        show("Cashback 5%", cashbackResult);

        auto freeId = manager.createOrder("free-delivery", Region::SaintPetersburg);
        manager.addItem(freeId, 2, 1);
        manager.setDelivery(freeId, courier);
        manager.applyPromotion(freeId, std::make_shared<FreeDeliveryPromotion>());
        check(manager.findOrder(freeId)->calculate().deliveryCost == Price::zero(), "акция бесплатной доставки обнуляет только доставку");

        auto giftId = manager.createOrder("gift", Region::SaintPetersburg);
        manager.addItem(giftId, 2, 1);
        manager.setDelivery(giftId, pickup);
        manager.applyPromotion(giftId, std::make_shared<GiftPromotion>("Коврик для мыши"));
        auto giftResult = manager.findOrder(giftId)->calculate();
        check(giftResult.gifts.size() == 1 && manager.findOrder(giftId)->calculate().gifts.size() == 1, "повторный расчёт не дублирует подарок");

        auto combinedId = manager.createOrder("combined", Region::SaintPetersburg);
        manager.addItem(combinedId, 1, 1);
        manager.addItem(combinedId, 2, 2);
        manager.setDelivery(combinedId, courier);
        Order* combined = manager.findOrder(combinedId);
        check(combined->applyPromotion(std::make_shared<PercentageDiscount>(1000)), "подключается процентная скидка");
        combined->applyPromotion(std::make_shared<CashbackPromotion>(500));
        combined->applyPromotion(std::make_shared<FreeDeliveryPromotion>());
        combined->applyPromotion(std::make_shared<GiftPromotion>("Коврик"));
        check(!combined->applyPromotion(std::make_shared<PercentageDiscount>(500)), "одна акция одного кода не добавляется дважды");
        auto combinedResult = combined->calculate();
        check(combinedResult.goodsSubtotal == Price::fromRubles(80000) &&
              combinedResult.goodsAfterDiscounts == Price::fromRubles(72000) &&
              combinedResult.cashback == Price::fromRubles(3600) &&
              combinedResult.deliveryCost == Price::zero() && combinedResult.total == Price::fromRubles(72000),
              "акции применяются в порядке скидка -> cashback -> доставка -> подарок");
        show("Все акции вместе", combinedResult);

        // 4. Observer, оплата один раз, фиксация цены и отмена с возвратом.
        auto payId = manager.createOrder("pay-client", Region::SaintPetersburg);
        manager.addItem(payId, 2, 2);
        manager.setDelivery(payId, pickup);
        manager.applyPromotion(payId, std::make_shared<CashbackPromotion>(500));
        Order* payOrder = manager.findOrder(payId);
        ConsoleObserver observer;
        check(payOrder->subscribe(observer) && !payOrder->subscribe(observer), "Observer подписывается без дубликатов");
        Price paidBefore = payOrder->calculate().total;
        check(manager.payOrder(payId) && !manager.payOrder(payId), "повторная оплата не создаёт второй платёж");
        check(observer.calls == 1 && manager.bonusBalance("pay-client") == Price::fromRubles(250), "Observer получает событие, cashback зачисляется");
        catalog.find(2)->setPrice(Price::fromRubles(9999));
        check(payOrder->calculate().total == paidBefore, "изменение каталога не меняет сумму после оплаты");
        payOrder->unsubscribe(observer);
        manager.shipOrder(payId); manager.shipOrder(payId);
        manager.deliverOrder(payId); manager.deliverOrder(payId);
        check(observer.calls == 1, "после отписки Observer не получает события");

        auto refundId = manager.createOrder("refund-client", Region::SaintPetersburg);
        manager.addItem(refundId, 3, 1);
        manager.setDelivery(refundId, pickup);
        manager.payOrder(refundId);
        Price refund = manager.findOrder(refundId)->paidAmount();
        manager.cancelOrder(refundId); manager.cancelOrder(refundId);
        check(manager.statistics().refunds == refund, "отмена после оплаты учитывает возврат один раз");

        // 5. Лимит активных заказов и итоговая статистика.
        std::vector<std::string> limitIds;
        for (int i = 0; i < 5; ++i) limitIds.push_back(manager.createOrder("limit-client", Region::SaintPetersburg));
        bool limitDenied = false;
        try { manager.createOrder("limit-client", Region::SaintPetersburg); }
        catch (const std::runtime_error&) { limitDenied = true; }
        check(limitDenied && manager.activeOrdersFor("limit-client") == 5, "шестой активный заказ отклоняется");
        manager.cancelOrder(limitIds.front());
        manager.createOrder("limit-client", Region::SaintPetersburg);
        check(manager.activeOrdersFor("limit-client") == 5, "отмена освобождает место для нового заказа");
        std::cout << "\nПример заказа:\n" << combined->toString() << '\n';

        auto stats = manager.statistics();
        std::cout << "\nЗаказов: " << stats.totalOrders << ", клиентов: " << stats.uniqueCustomers
                  << ", активных: " << stats.activeOrders << '\n'
                  << "Оплачено: " << stats.grossTurnover.toString()
                  << ", возвраты: " << stats.refunds.toString()
                  << ", чистый оборот: " << stats.netTurnover.toString() << '\n';
        check(stats.uniqueCustomers > 0 && stats.totalOrders >= 10, "менеджер считает клиентов и заказы");
        check(log.size() >= 5, "Proxy записывает расчёт, попадание в кеш и отказ");
        std::cout << "\nВсе демонстрационные проверки завершились успешно.\n";
        return 0;
    } catch (const std::exception& e) {
        std::cerr << "ОШИБКА: " << e.what() << '\n';
        return 1;
    }
}
