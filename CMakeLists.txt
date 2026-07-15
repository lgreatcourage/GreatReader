cmake_minimum_required(VERSION 3.19)
project(GreatReader LANGUAGES CXX)

find_package(Qt6 6.5 REQUIRED COMPONENTS Core Widgets Svg LinguistTools Concurrent Network)

qt_standard_project_setup()

find_package(ZLIB QUIET)

qt_add_executable(GreatReader
    WIN32 MACOSX_BUNDLE
    resources/resources.qrc
    hotkeyutils.cpp
    hotkeyutils.h
    hotkeymanager.cpp
    hotkeymanager.h
    iconutils.cpp
    iconutils.h
    apptheme.cpp
    apptheme.h
    readingtypographyutils.cpp
    readingtypographyutils.h
    booktextloader.cpp
    booktextloader.h
    main.cpp
    mainwindow.cpp
    mainwindow.h
    mainwindow.ui
    page/HomePage/homepage.h page/HomePage/homepage.cpp page/HomePage/homepage.ui
    page/AddBookPage/addbookpage.h page/AddBookPage/addbookpage.cpp page/AddBookPage/addbookpage.ui
    page/FolderBookPage/folderbookpage.h page/FolderBookPage/folderbookpage.cpp page/FolderBookPage/folderbookpage.ui
    page/MyReader/myreader.h page/MyReader/myreader.cpp page/MyReader/myreader.ui
    page/SettingsPage/settingspage.h page/SettingsPage/settingspage.cpp page/SettingsPage/settingspage.ui
)

qt_add_translations(
    TARGETS GreatReader
    TS_FILES GreatReader_zh_CN.ts
)

target_link_libraries(GreatReader
    PRIVATE
        Qt::Core
        Qt::Widgets
        Qt::Svg
        Qt::Concurrent
        Qt::Network
)

if (TARGET ZLIB::ZLIB)
    target_link_libraries(GreatReader PRIVATE ZLIB::ZLIB)
else()
    target_link_libraries(GreatReader PRIVATE z)
endif()

add_custom_command(TARGET GreatReader POST_BUILD
    COMMAND ${CMAKE_COMMAND} -E make_directory "$<TARGET_FILE_DIR:GreatReader>/covers"
    COMMAND ${CMAKE_COMMAND} -E copy_if_different
        "${CMAKE_CURRENT_SOURCE_DIR}/resources/covers/default_book_cover.png"
        "$<TARGET_FILE_DIR:GreatReader>/covers/default_book_cover.png"
    COMMAND ${CMAKE_COMMAND} -E copy_if_different
        "${CMAKE_CURRENT_SOURCE_DIR}/resources/covers/default_books_cover.png"
        "$<TARGET_FILE_DIR:GreatReader>/covers/default_books_cover.png"
    COMMAND ${CMAKE_COMMAND} -E make_directory "$<TARGET_FILE_DIR:GreatReader>/logo"
    COMMAND ${CMAKE_COMMAND} -E copy_if_different
        "${CMAKE_CURRENT_SOURCE_DIR}/resources/logo/app_logo.png"
        "$<TARGET_FILE_DIR:GreatReader>/logo/app_logo.png"
    COMMAND ${CMAKE_COMMAND} -E copy_if_different
        "${CMAKE_CURRENT_SOURCE_DIR}/resources/logo/logo.png"
        "$<TARGET_FILE_DIR:GreatReader>/logo/logo.png"
    COMMAND ${CMAKE_COMMAND} -E make_directory "$<TARGET_FILE_DIR:GreatReader>/resources"
    COMMAND ${CMAKE_COMMAND} -E copy_if_different
        "${CMAKE_CURRENT_SOURCE_DIR}/resources/styles.qss"
        "$<TARGET_FILE_DIR:GreatReader>/resources/styles.qss"
    COMMAND ${CMAKE_COMMAND} -E make_directory "$<TARGET_FILE_DIR:GreatReader>/resources/icon"
    COMMAND ${CMAKE_COMMAND} -E copy_if_different
        "${CMAKE_CURRENT_SOURCE_DIR}/resources/icon/rock_white.svg"
        "$<TARGET_FILE_DIR:GreatReader>/resources/icon/rock_white.svg"
    COMMAND ${CMAKE_COMMAND} -E copy_if_different
        "${CMAKE_CURRENT_SOURCE_DIR}/resources/icon/unrock_white.svg"
        "$<TARGET_FILE_DIR:GreatReader>/resources/icon/unrock_white.svg"
    COMMAND ${CMAKE_COMMAND} -E copy_if_different
        "${CMAKE_CURRENT_SOURCE_DIR}/resources/icon/search.svg"
        "$<TARGET_FILE_DIR:GreatReader>/resources/icon/search.svg"
    COMMENT "Copy default assets next to executable"
)

install(TARGETS GreatReader
    BUNDLE  DESTINATION .
    RUNTIME DESTINATION ${CMAKE_INSTALL_BINDIR}
    LIBRARY DESTINATION ${CMAKE_INSTALL_LIBDIR}
)

qt_generate_deploy_app_script(
    TARGET GreatReader
    OUTPUT_SCRIPT deploy_script
    NO_UNSUPPORTED_PLATFORM_ERROR
)
install(SCRIPT ${deploy_script})
