cmake_minimum_required(VERSION 3.21)

project(SupermarketCashier VERSION 3.0.1 LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

if(MSVC)
    add_compile_options(/utf-8)
endif()

set(CMAKE_AUTOMOC ON)
set(CMAKE_AUTORCC ON)
set(CMAKE_AUTOUIC ON)

find_package(Qt6 REQUIRED COMPONENTS Core Sql Network Widgets PrintSupport)

option(BUILD_TESTS "Build smoke tests" OFF)

set(COMMON_SOURCES
    src/data/user_repository.cpp
    src/data/history_repository.cpp
    src/services/inventoryservice.cpp
    src/data/reports.cpp
    src/data/database_migration.cpp
    src/data/inventory_repository.cpp
    src/data/order_repository.cpp
    src/data/statistics_repository.cpp
    src/models/shoppingcart.cpp
    src/services/checkoutservice.cpp
    src/data/databasemanager.cpp
    src/data/product_repository.cpp
    src/models/product.cpp
)

set(COMMON_HEADERS
    src/data/databasemanager.h
    src/data/product_repository.h
    src/models/product.h
    src/models/system_enums.h
    src/models/user.h
)

add_library(cashier_data STATIC ${COMMON_SOURCES} ${COMMON_HEADERS})
target_include_directories(cashier_data PUBLIC ${CMAKE_SOURCE_DIR})
target_link_libraries(cashier_data PUBLIC Qt6::Core Qt6::Sql Qt6::Network)

add_library(cashier_ui STATIC
    src/ui/userdialog.cpp src/ui/userdialog.h
    src/ui/dashboard.cpp
    src/ui/historydialog.cpp src/ui/historydialog.h
    src/ui/cashierwindow.cpp src/ui/cashierwindow.h src/ui/cashierwindow.ui
    src/ui/inventory_widget.cpp src/ui/inventory_widget.h src/ui/inventory_widget.ui
    src/ui/logindialog.cpp src/ui/logindialog.h src/ui/logindialog.ui
    src/ui/statistics_dialog.cpp src/ui/statistics_dialog.h src/ui/statistics_dialog.ui
)
target_link_libraries(cashier_ui PUBLIC cashier_data Qt6::Widgets Qt6::PrintSupport)

add_executable(SupermarketCashier main.cpp)
target_link_libraries(SupermarketCashier PRIVATE cashier_ui)
add_executable(SupermarketAdminConsole src/console/admin_console_main.cpp)
target_link_libraries(SupermarketAdminConsole PRIVATE cashier_data)

# The applications and GUI smoke test share one output directory.
add_custom_target(cashier_resources
    COMMAND ${CMAKE_COMMAND} -E copy_directory
        "${CMAKE_CURRENT_SOURCE_DIR}/resources/images/products"
        "$<TARGET_FILE_DIR:SupermarketCashier>/images/products"
    COMMAND ${CMAKE_COMMAND} -E make_directory "$<TARGET_FILE_DIR:SupermarketCashier>/data"
    COMMAND ${CMAKE_COMMAND} -E copy_if_different
        "${CMAKE_CURRENT_SOURCE_DIR}/resources/data/default_goods.db"
        "$<TARGET_FILE_DIR:SupermarketCashier>/data/default_goods.db"
    VERBATIM
)
add_dependencies(SupermarketCashier cashier_resources)
add_dependencies(SupermarketAdminConsole cashier_resources)

if(BUILD_TESTS)
    enable_testing()
    find_package(Python3 3.10 REQUIRED COMPONENTS Interpreter)
    add_test(NAME multi_terminal COMMAND ${Python3_EXECUTABLE} -B
        "${CMAKE_CURRENT_SOURCE_DIR}/tests/terminals.py" $<TARGET_FILE:SupermarketAdminConsole>)
    set_tests_properties(multi_terminal PROPERTIES TIMEOUT 100)
    add_executable(DatabaseManagerSmoke tests/database_manager_smoke.cpp)
    target_link_libraries(DatabaseManagerSmoke PRIVATE cashier_data)
    add_test(NAME database COMMAND DatabaseManagerSmoke)
    add_test(NAME password_migration COMMAND DatabaseManagerSmoke migration)

    add_executable(ProductRepositorySmoke tests/product_repository_smoke.cpp)
    target_link_libraries(ProductRepositorySmoke PRIVATE cashier_data)
    foreach(mode empty legacy resource checkout audit csv)
        add_test(NAME repository_${mode} COMMAND ProductRepositorySmoke ${mode})
    endforeach()

    add_executable(AuthenticationPermissionSmoke tests/auth_permission_smoke.cpp)
    target_link_libraries(AuthenticationPermissionSmoke PRIVATE cashier_ui)
    add_dependencies(AuthenticationPermissionSmoke cashier_resources)
    add_test(NAME permissions_and_cart COMMAND AuthenticationPermissionSmoke)
    add_test(NAME account_management COMMAND AuthenticationPermissionSmoke accounts)
    set_tests_properties(permissions_and_cart account_management PROPERTIES
        ENVIRONMENT "QT_QPA_PLATFORM=offscreen" TIMEOUT 60)
endif()

include(GNUInstallDirs)
install(TARGETS SupermarketCashier SupermarketAdminConsole
    RUNTIME DESTINATION ${CMAKE_INSTALL_BINDIR})
install(DIRECTORY resources/images/products DESTINATION ${CMAKE_INSTALL_BINDIR}/images)
install(FILES resources/data/default_goods.db DESTINATION ${CMAKE_INSTALL_BINDIR}/data)

install(DIRECTORY server DESTINATION ${CMAKE_INSTALL_BINDIR}
        PATTERN "__pycache__" EXCLUDE)

add_executable(PackAssets EXCLUDE_FROM_ALL tools/pack_assets.cpp)
target_link_libraries(PackAssets PRIVATE Qt6::Gui)
