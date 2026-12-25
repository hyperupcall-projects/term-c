# Used by Conan and by CI: builds a program against an installed termc.
cmake_minimum_required(VERSION 3.15)
project(consumer LANGUAGES C)
find_package(termc 0.1 CONFIG REQUIRED)
add_executable(consumer consumer.c)
target_link_libraries(consumer PRIVATE termc::termc)
