# 3.0.1 架构与数据说明

## 运行边界

```mermaid
flowchart LR
    A[桌面收银台] --> B[购物车与结算服务]
    B --> C[订单仓储]
    D[浏览器终端] -->|JSON| E[Python 网关]
    E -->|stdin JSON| F[Qt 控制台工作进程]
    F --> C
    F --> G[用户与商品仓储]
    C --> H[(中心主机 goods.db)]
    G --> H
    A --> I[库存服务与报表]
    I --> H
```

| 位置 | 职责 |
| --- | --- |
| main.cpp、src/console | 初始化、桌面登录、管理员命令行、终端工作进程 |
| src/models | Product、User、Money、ShoppingCart 数据与规则 |
| src/services | 购物车结算、小票生成、库存业务和操作原因 |
| src/data/database_migration.cpp | 创建表、迁移旧字段、首次导入与库存触发器 |
| src/data/databasemanager.*、user_repository.* | 共享连接、旧接口、账号验证和口令迁移 |
| src/data/product_repository.* | 商品增查、归档恢复、兼容旧仓储入口 |
| src/data/inventory_repository.cpp、order_repository.cpp | 并发库存调整、订单事务和整单退款 |
| src/data/history_repository.*、statistics_repository.cpp、reports.* | 订单搜索、聚合查询、经营口径和 CSV |
| src/ui | Widgets 窗口、管理员账号管理、历史小票、打印、报表和 QSS |
| server | Python 标准库网关和浏览器收银台 |
| resources | 示范数据与图片。默认库不保存运行账号和交易 |
| tests | 临时数据库、离屏界面与 HTTP 多终端测试 |

## 逻辑关系

```mermaid
erDiagram
    users ||--o{ sales : cashier
    sales ||--|{ order_items : contains
    products ||--o{ order_items : snapshot
    sales ||--o| refunds : reverses
    users ||--o{ refunds : operator
    products ||--o{ stock_log : changes
    sales ||--o| terminal_requests : retry
```

| 对象 | 主要字段及约定 |
| --- | --- |
| users | user_id、username、password、role、status、password_version、session_revision。登录后不将密码带回 UI |
| products | id 与 barcode 唯一、price、quantity、warning_stock、status、archived。归档不释放编号 |
| sales | sale_id、cashier_id、total_amount、paid_amount、change_amount、sale_time |
| order_items | sale_id、product_id、product_name、barcode、unit_price、quantity、subtotal。历史价格和名称独立保存 |
| refunds | sale_id 主键保证一单最多一次退款。operator_id、reason、refunded_at 记录经办信息 |
| stock_log | seq、product_id、before_qty、after_qty、note、changed_at，写入与库存更新共享事务 |
| terminal_requests | request_id、cashier_id、payload、sale_id，重试必须匹配原操作员和订单内容 |
| valid_sales | 视图，从销售记录中排除已登记退款的订单 |
| app_metadata | 记录资源导入版本，防止重复导入覆盖库存 |

交易计算采用整数分。为保留旧库兼容性，SQLite 的旧金额列仍以 REAL 元存储。时间使用中心主机本地时间。产品归档后仍可为原订单回补库存，遇到旧库中已经丢失的商品则整笔回滚。

## 终端协议

浏览器先 POST /login 传入 username、password。其余请求使用登录返回的 Bearer 会话标识，服务端从会话取得用户编号。POST /products 读取在售商品。POST /checkout 提交唯一 key、实收分 paid 和 items 数组，每行含 id、name、cents、qty。服务端复核商品快照、金额和库存，使用 BEGIN IMMEDIATE 串行提交。相同请求重试返回已有订单，冲突返回 409。POST /logout 作废会话。

数据库使用 WAL 模式。网关限制并发工作请求数，每个请求独立启动本机 Qt 工作进程。产品图、挂单及会话不在终端之间同步。多终端清单按需刷新，最终库存以结算事务为准。当前面向小型演示，不含异地复制、离线重放、真实支付或高可用部署。
