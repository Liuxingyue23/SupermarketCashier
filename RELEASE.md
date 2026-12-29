# 3.0.1 发布清单

1. 小组已同意公开项目源码并采用 [MIT 许可证](LICENSE)。核对 [素材说明](ASSETS.md)。
2. 用 git status 和 git ls-files 核对待提交文件。数据库仅保留 resources/data/default_goods.db。不要上传 build 目录、本地商品图、私钥、报表和实训 PDF。
3. 从干净源码按 [README](README.md) 构建，确认 11 项测试全部通过。推送后查看 GitHub Actions 的 Windows MSVC 构建结果。
4. 便携包用干净源码安装并部署 Qt。检查运行库许可文件与声明，在解压副本中初始化账号、完成登录和结算。原包不应包含 goods.db 或历史交易。
5. 确认通过后再创建 v3.0.1 标签，发布说明见 [版本历史](CHANGELOG.md)。本地带图演示目录请勿整包发布。
