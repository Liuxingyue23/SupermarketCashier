#include "inventoryservice.h"
#include "../data/product_repository.h"

bool InventoryService::apply(Product &product,const QString &operation,int quantity,
                             const QString &reason,const QString &operatorName,QString &error)
{
    if (operation!="商品入库" && reason.trimmed().isEmpty()) {
        error="报损和盘点必须填写原因。";
        return false;
    }
    Product next=product;
    bool valid=false;
    if (operation=="盘点调整" && quantity>=0) {next.setStock(quantity); valid=true;}
    else if (operation=="商品入库") valid=next.increaseStock(quantity);
    else if (operation=="商品报损") valid=next.decreaseStock(quantity);
    if (!valid) {error="数量无效、库存不足或操作类型不支持。"; return false;}
    const auto note=operation+" · "+operatorName+(reason.isEmpty()?"":" · "+reason);
    if (!InventoryRepository::adjustStock(product.productId(),product.stock(),next.stock(),note,&error))
        return false;
    product=next;
    return true;
}
