# 素材与依赖

| 内容 | 来源和发布范围 |
| --- | --- |
| resources/data/default_goods.db | 延续小组项目的 150 种示例商品、8 个分类。供初始化演示，商品名与价格仅为示例。 |
| 商品图 | 3.0 随附的 150 张 PNG 仅供本地演示。部分文件包含 AIGC 标记。来源与分发授权尚待确认，未纳入公开包。 |
| 分类图标与 docs 截图 | 应用用 Qt 绘制缺图占位图标。截图来自临时测试库，使用演示账号。 |
| 实训 PDF | 本地项目资料，未纳入公开包。 |
| Qt、SQLite 驱动与 MinGW 运行库 | Windows 便携包由 windeployqt 收集。对外分发前应核对实际版本、许可及随附声明。 |

## 添加本地图片

可在源码根目录执行以下命令，输入目录存放有使用权的 PNG，输出目录必须为空。文件名沿用商品编号。将生成的图片复制到 resources/images/products 后重新构建。请保留原图和来源记录。

```powershell
cmake --build build/cmake --target PackAssets
build/cmake/PackAssets.exe C:/shop/originals C:/shop/thumbnails
```
