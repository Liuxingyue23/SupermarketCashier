TEMPLATE = subdirs
CONFIG += ordered
SUBDIRS += app console
app.file = SupermarketCashier_app.pro
console.file = SupermarketCashier_console.pro
build_tests: SUBDIRS += tests
