# AuthenticationPermissionSmoke test
# Corresponds to the original CMake test target "AuthenticationPermissionSmoke"
# Tests login, role permissions, barcode cashiering and inventory window permissions.
# Requires Widgets because it instantiates UI classes.

QT += core sql network widgets printsupport
TEMPLATE = app
TARGET = AuthenticationPermissionSmoke
CONFIG += c++17 console

SOURCES += auth_permission_smoke.cpp

HEADERS += \
    ../src/data/databasemanager.h \
    ../src/data/product_repository.h \
    ../src/models/user.h \
    ../src/models/product.h \
    ../src/models/system_enums.h \
    ../src/ui/cashierwindow.h \
    ../src/ui/inventory_widget.h \
    ../src/ui/logindialog.h \
    ../src/ui/statistics_dialog.h

FORMS += \
    ../src/ui/cashierwindow.ui \
    ../src/ui/inventory_widget.ui \
    ../src/ui/logindialog.ui \
    ../src/ui/statistics_dialog.ui

INCLUDEPATH += ..

# Compile the shared source files directly (the simplest qmake approach)
SOURCES += \
    ../src/data/databasemanager.cpp \
    ../src/data/product_repository.cpp \
    ../src/models/product.cpp \
    ../src/ui/cashierwindow.cpp \
    ../src/ui/inventory_widget.cpp \
    ../src/ui/logindialog.cpp \
    ../src/ui/statistics_dialog.cpp

include(../runtime.pri)

OBJECTS_DIR = .obj/$$TARGET
SOURCES += ../src/models/shoppingcart.cpp ../src/services/checkoutservice.cpp
SOURCES += ../src/ui/historydialog.cpp
SOURCES += ../src/data/database_migration.cpp ../src/data/inventory_repository.cpp ../src/data/order_repository.cpp ../src/data/statistics_repository.cpp
SOURCES += ../src/data/reports.cpp
SOURCES += ../src/ui/dashboard.cpp
SOURCES += ../src/data/user_repository.cpp ../src/data/history_repository.cpp ../src/services/inventoryservice.cpp
SOURCES += ../src/ui/userdialog.cpp
