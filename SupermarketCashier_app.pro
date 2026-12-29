# SupermarketCashier — GUI application
# Corresponds to the original CMake target "SupermarketCashier"

QT += core sql network widgets printsupport
TEMPLATE = app
TARGET = SupermarketCashier
CONFIG += c++17

SOURCES += \
    main.cpp \
    src/data/databasemanager.cpp \
    src/data/product_repository.cpp \
    src/models/product.cpp \
    src/ui/cashierwindow.cpp \
    src/ui/inventory_widget.cpp \
    src/ui/logindialog.cpp \
    src/ui/statistics_dialog.cpp

HEADERS += \
    src/data/databasemanager.h \
    src/data/product_repository.h \
    src/models/product.h \
    src/models/system_enums.h \
    src/models/user.h \
    src/ui/cashierwindow.h \
    src/ui/inventory_widget.h \
    src/ui/logindialog.h \
    src/ui/statistics_dialog.h

FORMS += \
    src/ui/cashierwindow.ui \
    src/ui/inventory_widget.ui \
    src/ui/logindialog.ui \
    src/ui/statistics_dialog.ui

include(runtime.pri)

OBJECTS_DIR = .obj/$$TARGET
SOURCES += src/models/shoppingcart.cpp src/services/checkoutservice.cpp
SOURCES += src/ui/historydialog.cpp
SOURCES += src/data/database_migration.cpp src/data/inventory_repository.cpp src/data/order_repository.cpp src/data/statistics_repository.cpp
SOURCES += src/data/reports.cpp
SOURCES += src/ui/dashboard.cpp
SOURCES += src/data/user_repository.cpp src/data/history_repository.cpp src/services/inventoryservice.cpp
SOURCES += src/ui/userdialog.cpp
