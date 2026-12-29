#pragma once
#include "../models/product.h"
namespace InventoryService {
bool apply(Product &product,const QString &operation,int quantity,const QString &reason,
           const QString &operatorName,QString &error);
}
