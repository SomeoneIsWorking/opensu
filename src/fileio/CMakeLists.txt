add_library(paintedwall_fileio STATIC atomic_write.cpp checked_bytes.cpp frame_record.cpp host_path.cpp
    read_whole.cpp relative_path.cpp)
add_library(paintedwall::fileio ALIAS paintedwall_fileio)
if(WIN32)
    target_sources(paintedwall_fileio PRIVATE instance_lock_win32.cpp owner_only_write_win32.cpp
        folder_access_win32.cpp)
else()
    target_sources(paintedwall_fileio PRIVATE instance_lock_posix.cpp owner_only_write_posix.cpp
        folder_access_posix.cpp)
endif()
target_include_directories(paintedwall_fileio PUBLIC "${CMAKE_CURRENT_SOURCE_DIR}/..")
target_link_libraries(paintedwall_fileio PRIVATE lucent::lucent)
target_compile_features(paintedwall_fileio PUBLIC cxx_std_20)
paintedwall_warnings(paintedwall_fileio)
