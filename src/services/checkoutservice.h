#pragma once
#include "../models/shoppingcart.h"
#include "../models/user.h"

namespace CheckoutService {
QString money(qint64 cents);
bool checkout(const ShoppingCart &cart, const User &user, qint64 paid,
              QString &receipt, QString &error);
}
