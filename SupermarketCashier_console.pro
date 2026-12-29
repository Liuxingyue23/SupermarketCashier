# SupermarketAdminConsole — CLI administrative tool
# Corresponds to the original CMake target "SupermarketAdminConsole"

QT += core sql network
TEMPLATE = app
TARGET = SupermarketAdminConsole
CONFIG += c++17 console

SOURCES += \
    src/console/admin_console_main.cpp \
    src/data/databasemanager.cpp \
    src/data/product_repository.cpp \
    src/models/product.cpp

HEADERS += \
    src/data/databasemanager.h \
    src/data/product_repository.h \
    src/models/product.h \
    src/models/system_enums.h \
    src/models/user.h

include(runtime.pri)

OBJECTS_DIR = .obj/$$TARGET
SOURCES += src/models/shoppingcart.cpp src/services/checkoutservice.cpp
SOURCES += src/data/database_migration.cpp src/data/inventory_repository.cpp src/data/order_repository.cpp src/data/statistics_repository.cpp
SOURCES += src/data/reports.cpp
SOURCES += src/data/user_repository.cpp src/data/history_repository.cpp src/services/inventoryservice.cpp
