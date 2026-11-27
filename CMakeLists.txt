cmake_minimum_required(VERSION 3.21)

project(BiegaiOsnildoApp VERSION 1.1.0 LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_AUTOMOC ON)
set(CMAKE_AUTORCC ON)
set(CMAKE_AUTOUIC ON)

find_package(Qt6 6.5 REQUIRED COMPONENTS Widgets Sql)
qt_standard_project_setup()

# Fretes carregados só na primeira abertura (banco vazio).
# O arquivo real (data/biegai_osnildo.csv) fica apenas no computador e não vai para o Git.
# Sem ele, o programa usa os 600 fretes fictícios de data/fretes_exemplo.csv.
if(EXISTS "${CMAKE_CURRENT_SOURCE_DIR}/data/biegai_osnildo.csv")
    set(BIEGAI_SEED_CSV "${CMAKE_CURRENT_SOURCE_DIR}/data/biegai_osnildo.csv")
    message(STATUS "Dados iniciais: data/biegai_osnildo.csv (reais)")
else()
    set(BIEGAI_SEED_CSV "${CMAKE_CURRENT_SOURCE_DIR}/data/fretes_exemplo.csv")
    message(STATUS "Dados iniciais: data/fretes_exemplo.csv (ficticios)")
endif()
configure_file(resources/resources.qrc.in "${CMAKE_CURRENT_BINARY_DIR}/resources.qrc" @ONLY)

qt_add_executable(BiegaiOsnildoApp
    src/main.cpp
    src/calculations.h
    src/freight.h
    src/formatting.h
    src/database.h
    src/database.cpp
    src/freightrepository.h
    src/freightrepository.cpp
    src/freighttablemodel.h
    src/freighttablemodel.cpp
    src/freightfilterproxy.h
    src/freightfilterproxy.cpp
    src/deliverydialog.h
    src/deliverydialog.cpp
    src/freightdialog.h
    src/freightdialog.cpp
    src/mainwindow.h
    src/mainwindow.cpp
    ${CMAKE_CURRENT_BINARY_DIR}/resources.qrc
)

target_link_libraries(BiegaiOsnildoApp PRIVATE Qt6::Widgets Qt6::Sql)

# Pacote portátil para Windows (não precisa de Qt no outro computador).
# No Qt Creator, em Release: Ctrl+K, digite "cm pacote" e Enter.
# Gera BiegaiOsnildo-Pronto-v<versão>.zip ao lado da pasta do projeto.
if(WIN32)
    set(_biegai_qt_hints "")
    if(TARGET Qt6::qmake)
        get_target_property(_biegai_qmake Qt6::qmake IMPORTED_LOCATION)
        if(_biegai_qmake)
            get_filename_component(_biegai_qt_bin "${_biegai_qmake}" DIRECTORY)
            list(APPEND _biegai_qt_hints "${_biegai_qt_bin}")
        endif()
    endif()
    get_filename_component(_biegai_qt_prefix "${Qt6_DIR}/../../.." ABSOLUTE)
    list(APPEND _biegai_qt_hints "${_biegai_qt_prefix}/bin")
    find_program(BIEGAI_WINDEPLOYQT windeployqt HINTS ${_biegai_qt_hints} NO_DEFAULT_PATH)

    set(_biegai_pkg_name "BiegaiOsnildo-Pronto-v${PROJECT_VERSION}")
    set(_biegai_pkg_dir "${CMAKE_BINARY_DIR}/${_biegai_pkg_name}")
    get_filename_component(_biegai_pkg_zip "${CMAKE_SOURCE_DIR}/../${_biegai_pkg_name}.zip" ABSOLUTE)
    file(WRITE "${CMAKE_BINARY_DIR}/VERSAO.txt" "Biegai Osnildo - versao ${PROJECT_VERSION}\n")

    if(NOT BIEGAI_WINDEPLOYQT)
        add_custom_target(pacote
            COMMAND ${CMAKE_COMMAND} -E echo "windeployqt.exe nao encontrado na instalacao do Qt."
            COMMAND ${CMAKE_COMMAND} -E false)
    elseif(CMAKE_BUILD_TYPE AND NOT CMAKE_BUILD_TYPE STREQUAL "Release")
        add_custom_target(pacote
            COMMAND ${CMAKE_COMMAND} -E echo "Troque Debug para Release no Qt Creator antes de gerar o pacote."
            COMMAND ${CMAKE_COMMAND} -E false)
    else()
        add_custom_target(pacote
            COMMAND ${CMAKE_COMMAND} -E rm -rf "${_biegai_pkg_dir}"
            COMMAND ${CMAKE_COMMAND} -E make_directory "${_biegai_pkg_dir}"
            COMMAND ${CMAKE_COMMAND} -E copy "$<TARGET_FILE:BiegaiOsnildoApp>" "${_biegai_pkg_dir}/BiegaiOsnildoApp.exe"
            COMMAND "${BIEGAI_WINDEPLOYQT}" --release --no-translations --compiler-runtime "${_biegai_pkg_dir}/BiegaiOsnildoApp.exe"
            COMMAND ${CMAKE_COMMAND} -E copy "${CMAKE_SOURCE_DIR}/deployment/LEIA-ME-PARA-O-PAI.txt" "${_biegai_pkg_dir}/LEIA-ME.txt"
            COMMAND ${CMAKE_COMMAND} -E copy "${CMAKE_BINARY_DIR}/VERSAO.txt" "${_biegai_pkg_dir}/VERSAO.txt"
            COMMAND ${CMAKE_COMMAND} -E rm -f "${_biegai_pkg_zip}"
            COMMAND ${CMAKE_COMMAND} -E chdir "${CMAKE_BINARY_DIR}"
                    ${CMAKE_COMMAND} -E tar cf "${_biegai_pkg_zip}" --format=zip "${_biegai_pkg_name}"
            COMMAND ${CMAKE_COMMAND} -E echo "Pacote criado: ${_biegai_pkg_zip}"
            VERBATIM)
        add_dependencies(pacote BiegaiOsnildoApp)
    endif()
endif()

set_target_properties(BiegaiOsnildoApp PROPERTIES
    WIN32_EXECUTABLE TRUE
    MACOSX_BUNDLE TRUE
    MACOSX_BUNDLE_BUNDLE_VERSION ${PROJECT_VERSION}
    MACOSX_BUNDLE_SHORT_VERSION_STRING ${PROJECT_VERSION_MAJOR}.${PROJECT_VERSION_MINOR}
)

include(GNUInstallDirs)
install(TARGETS BiegaiOsnildoApp
    BUNDLE DESTINATION .
    RUNTIME DESTINATION ${CMAKE_INSTALL_BINDIR}
)

qt_generate_deploy_app_script(
    TARGET BiegaiOsnildoApp
    OUTPUT_SCRIPT deploy_script
    NO_TRANSLATIONS
    NO_UNSUPPORTED_PLATFORM_ERROR
)
install(SCRIPT ${deploy_script})
install(FILES deployment/LEIA-ME-PARA-O-PAI.txt DESTINATION .)

option(BIEGAI_BUILD_TESTS "Compilar testes das regras de cálculo" ON)
if(BIEGAI_BUILD_TESTS)
    enable_testing()
    add_executable(calculations_test tests/calculations_test.cpp)
    target_include_directories(calculations_test PRIVATE src)
    add_test(NAME calculations_test COMMAND calculations_test)
endif()
