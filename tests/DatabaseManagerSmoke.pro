# DatabaseManagerSmoke test
# Corresponds to the original CMake test target "DatabaseManagerSmoke"

QT += core sql network
TEMPLATE = app
TARGET = DatabaseManagerSmoke
CONFIG += c++17 console

SOURCES += database_manager_smoke.cpp

HEADERS += \
    ../src/data/databasemanager.h \
    ../src/data/product_repository.h \
    ../src/models/user.h \
    ../src/models/product.h \
    ../src/models/system_enums.h

INCLUDEPATH += ..

CONFIG -= debug_and_release app_bundle
SOURCES += \
    ../src/data/databasemanager.cpp \
    ../src/data/product_repository.cpp \
    ../src/models/product.cpp

OBJECTS_DIR = .obj/$$TARGET
SOURCES += ../src/models/shoppingcart.cpp ../src/services/checkoutservice.cpp
SOURCES += ../src/data/database_migration.cpp ../src/data/inventory_repository.cpp ../src/data/order_repository.cpp ../src/data/statistics_repository.cpp
SOURCES += ../src/data/reports.cpp
SOURCES += ../src/data/user_repository.cpp ../src/data/history_repository.cpp ../src/services/inventoryservice.cpp
