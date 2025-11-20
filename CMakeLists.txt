cmake_minimum_required(VERSION 3.16)
project(RTSpeech VERSION 1.0.0 LANGUAGES CXX)

# C++17 표준 설정
set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

# 컴파일 옵션
if(CMAKE_CXX_COMPILER_ID MATCHES "GNU|Clang")
    add_compile_options(-Wall -Wextra -Wpedantic)
    if(CMAKE_BUILD_TYPE STREQUAL "Debug")
        add_compile_options(-g -O0 -fsanitize=address)
        add_link_options(-fsanitize=address)
    else()
        add_compile_options(-O3)
    endif()
endif()

# 외부 라이브러리 찾기
find_package(Threads REQUIRED)
find_package(PkgConfig REQUIRED)

# ncurses 라이브러리 (TUI)
set(CURSES_NEED_NCURSES TRUE)
find_package(Curses REQUIRED)

# whisper.cpp 라이브러리 설정
set(WHISPER_DIR ${CMAKE_CURRENT_SOURCE_DIR}/lib/whisper.cpp)
if(EXISTS ${WHISPER_DIR})
    add_subdirectory(${WHISPER_DIR})
else()
    message(WARNING "whisper.cpp not found. Please clone it to lib/whisper.cpp")
endif()

# 소스 파일 수집
set(CORE_SOURCES
    src/core/AudioProcessor.cpp
    src/core/WhisperWrapper.cpp
    src/core/TranscriptionManager.cpp
)

set(UI_SOURCES
    src/ui/TUIManager.cpp
    src/ui/FileExplorer.cpp
    src/ui/ProgressBar.cpp
    src/ui/ScrollableTextView.cpp
)

set(UTILS_SOURCES
    src/utils/FileSystem.cpp
)

set(MODEL_SOURCES
    src/models/AudioFile.cpp
)

# 실행 파일 생성
add_executable(rtspeech
    src/main.cpp
    ${CORE_SOURCES}
    ${UI_SOURCES}
    ${UTILS_SOURCES}
    ${MODEL_SOURCES}
)

# Include 디렉터리 설정
target_include_directories(rtspeech PRIVATE
    ${CMAKE_CURRENT_SOURCE_DIR}/src
    ${CMAKE_CURRENT_SOURCE_DIR}/src/core
    ${CMAKE_CURRENT_SOURCE_DIR}/src/ui
    ${CMAKE_CURRENT_SOURCE_DIR}/src/utils
    ${CMAKE_CURRENT_SOURCE_DIR}/src/models
    ${CURSES_INCLUDE_DIRS}
)

# 라이브러리 링크
target_link_libraries(rtspeech PRIVATE
    ${CMAKE_THREAD_LIBS_INIT}
    ${CURSES_LIBRARIES}
    ${CMAKE_DL_LIBS}  # dlopen 등을 위해
)

# whisper 라이브러리 링크 (존재하는 경우)
if(TARGET whisper)
    target_link_libraries(rtspeech PRIVATE whisper)
endif()

# 리소스 파일 복사
file(MAKE_DIRECTORY ${CMAKE_BINARY_DIR}/resources/models)
configure_file(
    ${CMAKE_SOURCE_DIR}/resources/models/README.md
    ${CMAKE_BINARY_DIR}/resources/models/README.md
    COPYONLY
)

# 설치 규칙
install(TARGETS rtspeech
    RUNTIME DESTINATION bin
)

install(DIRECTORY resources/
    DESTINATION share/rtspeech/resources
)

# 테스트 설정 (옵션)
option(BUILD_TESTS "Build test programs" OFF)
if(BUILD_TESTS)
    enable_testing()
    add_subdirectory(tests)
endif()

# 정보 출력
message(STATUS "RTSpeech Configuration:")
message(STATUS "  C++ Standard: ${CMAKE_CXX_STANDARD}")
message(STATUS "  Build Type: ${CMAKE_BUILD_TYPE}")
message(STATUS "  Compiler: ${CMAKE_CXX_COMPILER_ID}")
message(STATUS "  NCurses: ${CURSES_LIBRARIES}")