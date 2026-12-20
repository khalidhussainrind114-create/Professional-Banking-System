cmake_minimum_required(VERSION 3.16)
project(ProfessionalBankingSystem VERSION 1.5 LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

option(BUILD_DESKTOP "Build the Qt 6 desktop application (required for the full GUI project)" ON)

add_library(banking_core
    src/Storage.cpp
    src/BankSystem.cpp
    src/Exports.cpp
    include/banking/BankSystem.h
    include/banking/Models.h
    include/banking/Validation.h
    include/banking/Storage.h
    include/banking/Exports.h
    include/banking/CircularQueue.h
    include/banking/dsa/Algorithms.h
    include/banking/dsa/HashTable.h
    include/banking/dsa/RecordIndex.h
)
target_include_directories(banking_core PUBLIC ${CMAKE_CURRENT_SOURCE_DIR}/include)

add_executable(banking_app src/main.cpp)
target_link_libraries(banking_app PRIVATE banking_core)

add_executable(banking_tests tests/integration_test.cpp)
target_link_libraries(banking_tests PRIVATE banking_core)

add_executable(banking_reliability_tests tests/reliability_test.cpp)
target_link_libraries(banking_reliability_tests PRIVATE banking_core)

add_executable(banking_dsa_tests tests/dsa_test.cpp)
target_include_directories(banking_dsa_tests PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/include)

add_executable(banking_migration_tests tests/migration_test.cpp)
target_link_libraries(banking_migration_tests PRIVATE banking_core)

add_executable(banking_validation_tests tests/validation_test.cpp)
target_link_libraries(banking_validation_tests PRIVATE banking_core)

enable_testing()
add_test(NAME banking_integration COMMAND banking_tests)
add_test(NAME banking_reliability COMMAND banking_reliability_tests)
add_test(NAME banking_dsa COMMAND banking_dsa_tests)
add_test(NAME banking_migration COMMAND banking_migration_tests)
add_test(NAME banking_validation COMMAND banking_validation_tests)
set_tests_properties(banking_integration banking_reliability banking_migration banking_validation PROPERTIES WORKING_DIRECTORY ${CMAKE_CURRENT_BINARY_DIR})

if(BUILD_DESKTOP)
    # Make Qt a required dependency for the default project configuration.
    # This prevents a "successful" configure that silently omits the desktop app.
    find_package(Qt6 6.2 REQUIRED COMPONENTS Widgets)
    set(CMAKE_AUTORCC ON)

    add_executable(banking_desktop WIN32
        src/gui_main.cpp
        src/MainWindow.cpp
        include/banking/gui/MainWindow.h
        resources/resources.qrc
    )
    target_link_libraries(banking_desktop PRIVATE banking_core Qt6::Widgets)
    target_include_directories(banking_desktop PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/include)
    message(STATUS "Qt 6 desktop application enabled: banking_desktop")
else()
    message(STATUS "BUILD_DESKTOP=OFF: configuring backend and automated tests only")
endif()
