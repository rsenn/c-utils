# include_directories("${CMAKE_SOURCE_DIR}")
include_directories(${CMAKE_SOURCE_DIR})

include_directories(${CMAKE_CURRENT_SOURCE_DIR})

link_directories(${CMAKE_BINARY_DIR})

if(OVERRIDE_DEPS)
  link_libraries(${OVERRIDE_DEPS})
else(OVERRIDE_DEPS)
  link_libraries(cpp ini sse utf8 strview range slist dlist cb cbmap cdb charbuf critbit bmap playlist coff omf sig ucs textbuf set elf pe macho uri textcode terminal dns gpio tls binfmt walk dirlist arena xml tokenizer json charbuf ihex http hmap hashmap iarray strlist errmsg pathmap path stralloc mmap str taia tai buffer open uint32 fmt iob io iom
                  scan unix socket env safemult wait uint64 uint16 seek ndelay process byte stralloc)
endif(OVERRIDE_DEPS)

file(GLOB TESTS test_*.c)

if(WINDOWS_NATIVE)
  # these need POSIX-only headers or calls (sys/wait.h, sys/mman.h,
  # sys/socket.h, termios.h, fcntl, POSIX signals, one-argument mkdir)
  foreach(T buffer dns env gaps http iob mmap process sig terminal tls wait walk)
    list(FILTER TESTS EXCLUDE REGEX "/test_${T}\\.c$")
  endforeach(T)
endif(WINDOWS_NATIVE)

string(REGEX REPLACE "([^ ;]*/tests/test_|\\.c)" "" TEST_NAMES "${TESTS}")

#message("Tests: ${TEST_NAMES}")
#foreach(TEST ${TEST_NAMES})
#  add_test(NAME test_${TEST} COMMAND test_${TEST})
#endforeach()

add_executable(all_tests all_tests.c unit_test_runner.c unit_test.h unit_test.c ${TESTS})
target_compile_definitions(all_tests PRIVATE ${COMPRESS_LIBRARY_DEFINES})
# the module is called `debug`, which target_link_libraries reads as the keyword
# for the Debug configuration, so it is linked by file
target_link_libraries(all_tests ${WORDEXP_LIBRARY} ${ZLIB_LIBRARY} ${COMPRESSION_LIBRARIES})
if(NOT OVERRIDE_DEPS)
  add_dependencies(all_tests debug)
  target_link_libraries(all_tests $<TARGET_FILE:debug>)
endif(NOT OVERRIDE_DEPS)

if(DO_TESTS)
  include(CTest)
  add_test(NAME all_tests COMMAND all_tests WORKING_DIRECTORY "${CMAKE_CURRENT_SOURCE_DIR}"
    #BUILD_DEPENDS all_tests
    )
endif()


add_executable(scaling EXCLUDE_FROM_ALL scaling.c)
target_link_libraries(scaling ${ZLIB_LIBRARY} ${COMPRESSION_LIBRARIES})

add_executable(fuzz EXCLUDE_FROM_ALL fuzz.c)
target_link_libraries(fuzz ${ZLIB_LIBRARY} ${COMPRESSION_LIBRARIES})
