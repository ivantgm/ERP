# Compilacao do ERP no Linux. No Windows, use a ERP.sln (Visual Studio 2022).
#
#   cmake --preset debug && cmake --build --preset debug
#
# O programa fica em build/debug, com as pastas layouts e manual ao lado, e e la que ele
# grava o config.db e o erp.db: nao apague a pasta build, apaga os dados junto.
cmake_minimum_required(VERSION 3.21)
project(ERP LANGUAGES C CXX)

if(WIN32)
    message(FATAL_ERROR "No Windows, compile pela ERP.sln.")
endif()

if(NOT CMAKE_BUILD_TYPE)
    set(CMAKE_BUILD_TYPE Debug CACHE STRING "Debug ou Release" FORCE)
endif()

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)
set(CMAKE_EXPORT_COMPILE_COMMANDS ON) # para o IntelliSense do VSCode

find_package(PkgConfig REQUIRED)
find_package(wxWidgets 3.2 REQUIRED COMPONENTS stc core base)
find_package(SQLite3 REQUIRED)
find_package(OpenSSL REQUIRED COMPONENTS Crypto) # senhas; no Windows, o proprio sistema faz
find_package(nlohmann_json REQUIRED)
pkg_check_modules(MARIADB IMPORTED_TARGET libmariadb)

# Arquivo novo entra sozinho aqui, mas continua precisando ir no ERP.vcxproj.
file(GLOB FONTES CONFIGURE_DEPENDS
    ERP/*.cpp ERP/Class/*.cpp ERP/Ctrl/*.cpp ERP/Dados/*.cpp ERP/Frame/*.cpp ERP/Panel/*.cpp)

add_executable(ERP ${FONTES})
target_include_directories(ERP PRIVATE ERP/Class ERP/Ctrl ERP/Dados ERP/Frame ERP/Panel)
target_compile_definitions(ERP PRIVATE $<$<CONFIG:Debug>:_DEBUG>)
target_compile_options(ERP PRIVATE -Wall)

# SYSTEM: sem os avisos dos .h do wxWidgets.
target_include_directories(ERP SYSTEM PRIVATE ${wxWidgets_INCLUDE_DIRS})
target_compile_definitions(ERP PRIVATE ${wxWidgets_DEFINITIONS})
target_compile_options(ERP PRIVATE ${wxWidgets_CXX_FLAGS})
target_link_directories(ERP PRIVATE ${wxWidgets_LIBRARY_DIRS})
target_link_libraries(ERP PRIVATE ${wxWidgets_LIBRARIES}
    SQLite::SQLite3 OpenSSL::Crypto nlohmann_json::nlohmann_json)

if(MARIADB_FOUND)
    target_compile_definitions(ERP PRIVATE ERP_COM_MYSQL)
    target_link_libraries(ERP PRIVATE PkgConfig::MARIADB)
else()
    message(STATUS "Sem a libmariadb: o MySQL so vai mostrar um aviso. Para incluir: sudo apt install libmariadb-dev")
endif()

# Layouts dos cadastros e manual, lidos das pastas ao lado do executavel.
file(GLOB LAYOUTS CONFIGURE_DEPENDS ERP/layouts/*.json)
file(GLOB IMAGENS CONFIGURE_DEPENDS manual/imagens/*)
set(COPIAS)
foreach(arquivo IN LISTS LAYOUTS IMAGENS ITEMS ${CMAKE_SOURCE_DIR}/manual/manual.html)
    get_filename_component(nome ${arquivo} NAME)
    if(arquivo IN_LIST LAYOUTS)
        set(destino layouts/${nome})
    elseif(arquivo IN_LIST IMAGENS)
        set(destino manual/imagens/${nome})
    else()
        set(destino manual/${nome})
    endif()
    add_custom_command(OUTPUT ${CMAKE_BINARY_DIR}/${destino}
        COMMAND ${CMAKE_COMMAND} -E copy ${arquivo} ${CMAKE_BINARY_DIR}/${destino}
        DEPENDS ${arquivo} VERBATIM)
    list(APPEND COPIAS ${CMAKE_BINARY_DIR}/${destino})
endforeach()
add_custom_target(arquivos ALL DEPENDS ${COPIAS})
add_dependencies(ERP arquivos)
