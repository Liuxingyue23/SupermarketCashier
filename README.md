# 快乐购 · SupermarketCashier 3.0.1

一套 C++17、Qt Widgets 和 SQLite 实现的超市收银系统。桌面端负责收银、库存与经营分析，浏览器终端可通过同一台主机的服务协同收款。项目源自小组编程实训，2.1 与 3.0 为在小组原有成果基础上的后续改进。

[![Windows CI](https://github.com/Liuxingyue23/SupermarketCashier/actions/workflows/ci.yml/badge.svg?branch=main)](https://github.com/Liuxingyue23/SupermarketCashier/actions/workflows/ci.yml) · [MIT](LICENSE) · [版本下载](https://github.com/Liuxingyue23/SupermarketCashier/releases/latest)

[快速体验](#体验一次完整交易) · [用户管理](#用户管理) · [多终端收银](#多终端收银) · [经营分析](#经营分析) · [构建与测试](#构建与测试)

**3.0.1** 修复了跨日退款在 CSV 中被当作文本的问题，增加旧商品库预检和控制台密码隐藏。公开源码与便携包使用分类图标，保留 150 种示例商品。可自行添加已获授权的本地图片，详见 [素材说明](ASSETS.md)。

![桌面收银台](docs/cashier.png)

## 体验一次完整交易

1. 按下方 [构建与测试](#构建与测试) 步骤生成 Windows 便携包，进入可写的 `build/portable/bin` 目录，运行 `SupermarketCashier.exe`。首次启动设置管理员 `admin` 的密码，至少 8 位。没有预置通用密码。
2. 搜索商品或扫描条码。可用示例编号 `1001` 和 `1002`，各买一件应收 7.00 元。按 F2 输入 10 元，小票应显示找零 3 元。
3. 点击“订单与流水”，按小票单号查找交易。管理员可填写原因登记整单退款并回补库存。只记录线下支付与退款，不连接真实支付渠道。
4. 打开“经营看板”，选择每日收支、退款记录、当前库存等报表，导出 CSV 或 PDF。库存管理中的归档保留商品及其库存，管理员可从看板的“已归档”恢复。
5. 管理员在左侧打开“用户管理”，点击“创建账号”，填写用户名、角色和两次密码即可。默认角色为收银员。交互式控制台输入密码时关闭回显，密码可包含空格。

## 用户管理

![用户管理测试界面](docs/accounts.png)

- 可按用户名搜索。选择其他账号后，可以重置密码、在管理员与收银员之间修改角色、停用或重新启用账号。密码至少 8 位，列表不显示密码。
- 当前账号不可给自己降权、停用自己或直接重置自己的密码。通过“收银 → 修改密码”验证原密码后修改。
- 变更账号后，旧登录会话失效。桌面端定期检查并要求重新登录，浏览器在下次请求时提示重新登录。重新启用不会恢复先前的会话。操作前请提醒对方处理尚未结算的购物车和挂单。
- 账号列表冲突时，刷新并重新选择要操作的账号。停用保留历史交易。截图中使用独立测试账号，并非新库默认账号。


| 快捷键 | 用途 |
| --- | --- |
| Enter | 搜索框内按完整条码或唯一名称匹配加入商品 |
| F2 / F3 | 收款 / 挂单与恢复 |
| F5 / Delete | 刷新商品 / 删除表格中选中的商品 |

挂单仅保存在当前窗口内，支持一笔。注销或关窗后清空。多终端操作后按 F5 更新显示，结算时服务器会重新校验库存及单价。

## 多终端收银

![浏览器收银](docs/terminal.png)

中心主机需先运行桌面端完成初始化，并安装 Python 3.10+。便携包内双击 `server/start-local.cmd` 后，在浏览器打开 [本机终端](http://127.0.0.1:8765)。可打开两个窗口分别登录。按 Ctrl+C 停止服务。桌面版单独使用无需 Python。

从源码根目录启动开发服务可使用以下命令，先在对应构建目录初始化运行库。

```powershell
python -B server/serve.py --bin build/cmake
```

其他设备接入时，在中心主机上指定实际网卡 IP、匹配该地址且客户端信任的 TLS 证书和私钥，浏览器使用 HTTPS。证书与私钥应放在仓库外。

```powershell
python -B server/serve.py --bin build/cmake --host 192.168.1.20 --port 8765 --cert C:/certs/shop.crt --key C:/certs/shop.key
```

远端通过 API 访问中心主机的 SQLite，数据库文件始终位于主机本地。服务仅适合受控环境中的教学演示，未做公网部署和大规模负载测试。会话最多持续 8 小时，重启后需登录。网络中断时保留当前页面，使用“重试原订单”，避免新建第二笔订单。页面关闭后应先到桌面端核对订单。

## 经营分析

![经营看板](docs/dashboard.png)

- 有效销售、销量、客单价、品类、收银员和高峰时段均按原销售日期计算，剔除已退款订单。环比使用前一等长区间。
- 每日收支按销售和退款各自发生日计算。跨日退款会影响退款日的净流入。退款记录保留原单号与经办人。
- 库存、预警和归档为当前快照。周转次数按区间销量除以期初期末平均件数估算，缺少历史流水时可能有偏差。品类按商品当前分类统计。
- 新库含 150 种商品、8 个示例类别。截图中额外的测试商品和交易来自临时测试库。

## 构建与测试

本机验证环境为 Windows x64、Qt 6.11.1、MinGW 13.1。需要 Qt 6.5+ 的 Core、Network、Sql、Widgets、PrintSupport 与 SQLite 插件。测试另需 Python 3.10+。从设置好 Qt 和编译器路径的终端执行。

```powershell
cmake -S . -B build/cmake -G "MinGW Makefiles" -DBUILD_TESTS=ON
cmake --build build/cmake --parallel 4
ctest --test-dir build/cmake --output-on-failure
cmake --install build/cmake --prefix build/portable
windeployqt --release --compiler-runtime --no-translations build/portable/bin/SupermarketCashier.exe build/portable/bin/SupermarketAdminConsole.exe
```

如果找不到 Qt，在配置命令中加上 `-DCMAKE_PREFIX_PATH=你的Qt套件目录`。Qt Creator 可打开 CMakeLists.txt 或 SupermarketCashier.pro。qmake 的完整测试步骤见 [贡献指南](CONTRIBUTING.md)。

## 升级与备份

- 运行库是程序旁的 `goods.db`。程序和终端全部关闭后，备份整个运行数据目录，包括存在的 WAL 和 SHM 文件。仅在副本上升级，勿覆盖已投入使用的数据库。不要让旧程序打开新库。
- 检测到异常价格、库存、预警值、商品标识或状态时，升级会停止。查看数据库旁的 `migration-errors-*.json`，对照备份在副本中修正后再试。报告可能含商品信息，请勿提交。
- 保留历史账号与交易。旧版明文密码自动迁移为带随机盐的 PBKDF2 摘要，仍需自行修改旧默认密码。已导入过的示例库保留原分类。旧版曾物理删除的商品无法自动找回。
- 不提交真实交易数据、证书私钥或导出报表。

## 许可证

本项目源码采用 [MIT 许可证](LICENSE)，版权归 SupermarketCashier Contributors 所有。Qt 等第三方依赖遵循各自的许可条款，详见 [素材与依赖](ASSETS.md)。

[团队贡献](TEAM.md) · [发布清单](RELEASE.md) · [架构与数据库](PROJECT_STRUCTURE.md) · [版本历史](CHANGELOG.md) · [贡献指南](CONTRIBUTING.md)
