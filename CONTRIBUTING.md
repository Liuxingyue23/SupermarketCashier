# 贡献指南

小组成员提交时请说明本人负责的模块、修改前后的行为及测试步骤。业务逻辑变动需要覆盖成功与失败场景。修改数据库时兼顾已有数据，用临时副本验证升级。不要在截图中展示真实账号和交易信息。

CMake 测试命令见 README。使用 qmake 时在项目根目录执行：

```powershell
New-Item -ItemType Directory -Force build/qmake | Out-Null
Push-Location build/qmake
qmake ../../SupermarketCashier.pro CONFIG+=build_tests
mingw32-make -j4
.\tests\DatabaseManagerSmoke.exe
.\tests\DatabaseManagerSmoke.exe migration
foreach ($mode in 'empty','legacy','resource','checkout','csv','audit') {
    .\tests\ProductRepositorySmoke.exe $mode
}
.\tests\AuthenticationPermissionSmoke.exe -platform offscreen
.\tests\AuthenticationPermissionSmoke.exe accounts -platform offscreen
python -B ../../tests/terminals.py ./SupermarketAdminConsole.exe
Pop-Location
```

测试使用临时库。设置环境变量 `CASHIER_PREVIEW` 为绝对 PNG 路径，可通过界面测试生成桌面预览，经营看板和账号管理截图保存在同一目录。

GitHub 工作流在推送、拉取请求和手动运行时构建 Windows 版本并上传测试日志，不会自动发布 Release。正式发布需由维护者确认团队署名、授权与随附资源许可。
