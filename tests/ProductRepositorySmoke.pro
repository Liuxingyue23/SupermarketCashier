# ProductRepositorySmoke test
# Corresponds to the original CMake test target "ProductRepositorySmoke"

QT += core sql network
TEMPLATE = app
TARGET = ProductRepositorySmoke
CONFIG += c++17 console

SOURCES += product_repository_smoke.cpp
SOURCES += \
    ../src/data/databasemanager.cpp \
    ../src/data/product_repository.cpp \
    ../src/models/product.cpp

HEADERS += \
    ../src/data/product_repository.h \
    ../src/models/product.h \
    ../src/models/system_enums.h

INCLUDEPATH += ..

CONFIG -= debug_and_release app_bundle

OBJECTS_DIR = .obj/$$TARGET
SOURCES += ../src/models/shoppingcart.cpp ../src/services/checkoutservice.cpp
SOURCES += ../src/data/database_migration.cpp ../src/data/inventory_repository.cpp ../src/data/order_repository.cpp ../src/data/statistics_repository.cpp
SOURCES += ../src/data/reports.cpp
SOURCES += ../src/data/user_repository.cpp ../src/data/history_repository.cpp ../src/services/inventoryservice.cpp
