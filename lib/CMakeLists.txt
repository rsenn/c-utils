include(${CMAKE_CURRENT_SOURCE_DIR}/../cmake/Functions.cmake)

include_directories_nosys(${BROTLI_INCLUDE_DIR} ${BZIP2_INCLUDE_DIR} ${LIBLZMA_INCLUDE_DIR} ${ZLIB_INCLUDE_DIR})

include(${CMAKE_CURRENT_SOURCE_DIR}/../cmake/CheckWinSock.cmake)
if(WINDOWS)
  check_winsock()
endif(WINDOWS)

if(CMAKE_COMPILER_IS_GNUCC OR "${CMAKE_C_COMPILER_ID}" STREQUAL "Clang" OR "${CMAKE_C_COMPILER_ID}" STREQUAL "GNU")
  if(NOT "${CMAKE_SYSTEM_NAME}" STREQUAL "Windows")
    set(iarray_SOURCES ${CMAKE_CURRENT_SOURCE_DIR}/cas.S)
  endif(NOT "${CMAKE_SYSTEM_NAME}" STREQUAL "Windows")
endif(CMAKE_COMPILER_IS_GNUCC OR "${CMAKE_C_COMPILER_ID}" STREQUAL "Clang" OR "${CMAKE_C_COMPILER_ID}" STREQUAL "GNU")

set(MODSUBDIRS
    alloc
    arena
    array
    binfmt
    bmap
    buffer
    byte
    case
    cdb
    cb
    cbmap
    charbuf
    coff
    critbit
    cpp
    debug
    dirlist
    dlist
    dns
    elf
    env
    errmsg
    fmt
    gpio
    hashmap
    hmap
    http
    iarray
    ihex
    ini
    io
    iob
    iom
    json
    macho
    mmap
    ndelay
    omf
    open
    path
    pathmap
    pe
    playlist
    process
    range
    safemult
    scan
    seek
    set
    sig
    slist
    socket
    sse
    str
    stralloc
    strarray
    strlist
    strview
    tai
    taia
    terminal
    textbuf
    textcode
    tls
    tokenizer
    ucs
    uint16
    uint32
    uint64
    unix
    uri
    utf8
    wait
    walk
    xml)

file(GLOB MODHEADERS ${CMAKE_CURRENT_SOURCE_DIR}/*.h)

set(LIB_SOURCES)

foreach(LIBNAME ${MODSUBDIRS})
  file(GLOB MODHEADERS ${CMAKE_CURRENT_SOURCE_DIR}/${LIBNAME}.h ${CMAKE_CURRENT_SOURCE_DIR}/${LIBNAME}_*.h)
  file(GLOB MODSOURCES ${CMAKE_CURRENT_SOURCE_DIR}/${LIBNAME}/*.c)

  if(NOT MODSOURCES)
    file(GLOB MODSOURCES ${CMAKE_CURRENT_SOURCE_DIR}/${LIBNAME}_*.c)
  endif()

  set(EXTRA_SOURCES ${${LIBNAME}_SOURCES})
  set(EXTRA_DEFS "${${LIBNAME}_DEFS}")
  set(EXTRA_LIBS "${${LIBNAME}_LIBS}")

  #set(ALL_SOURCES ${LIB_SOURCES})
  list(APPEND ALL_SOURCES ${LIB_SOURCES} ${MODSOURCES} ${MODHEADERS} ${EXTRA_SOURCES})
  set(LIB_SOURCES "${ALL_SOURCES}" PARENT_SCOPE)

  if(NOT BUILD_SHARED AND NOT BUILD_STATIC)
    add_library("${LIBNAME}" STATIC ${MODSOURCES} ${MODHEADERS} ${EXTRA_SOURCES})
    if(BUILD_SHARED_LIBS)
      add_library("${LIBNAME}-shared" SHARED ${MODSOURCES} ${MODHEADERS} ${EXTRA_SOURCES})
      set_target_properties("${LIBNAME}-shared" PROPERTIES PREFIX "lib" COMPILE_FLAGS "${WARN_C_COMPILER_FLAGS} -fPIC"
                                                           COMPILE_DEFINITIONS "${EXTRA_DEFS}")
    endif(BUILD_SHARED_LIBS)
    set_target_properties("${LIBNAME}" PROPERTIES PREFIX "" COMPILE_FLAGS
                                                            "${WARN_C_COMPILER_FLAGS} ${${LIBNAME}_COMPILE_FLAGS}")
    if(EXTRA_LIBS)
      target_link_libraries("${LIBNAME}" PRIVATE ${EXTRA_LIBS})
    endif(EXTRA_LIBS)
  endif(NOT BUILD_SHARED AND NOT BUILD_STATIC)
endforeach(LIBNAME)

if(NOT BUILD_SHARED AND NOT BUILD_STATIC)
  set_target_properties(io PROPERTIES COMPILE_FLAGS "${MUX_DEFS}")

  foreach(NETLIB dns http io ndelay socket)
    target_link_libraries(${NETLIB} PRIVATE ${LIBMSWSOCK})
  endforeach()

  target_link_libraries(alloc PRIVATE byte)
  target_link_libraries(arena PRIVATE byte mmap)
  target_link_libraries(dirlist PRIVATE arena byte str utf8)
  target_link_libraries(walk PRIVATE dirlist arena byte str)
  target_link_libraries(unix PRIVATE stralloc buffer ndelay utf8 dirlist arena)
  target_link_libraries(array PRIVATE safemult byte str)
  target_link_libraries(binfmt PRIVATE elf pe coff omf macho mmap byte str scan)
  if(USE_ZLIB)
    target_link_libraries(buffer PRIVATE alloc byte fmt mmap open str ${ZLIB_LIBRARIES})
  else(USE_ZLIB)
    target_link_libraries(buffer PRIVATE alloc byte fmt mmap open str)
  endif(USE_ZLIB)
  target_compile_definitions(buffer PRIVATE  ${COMPRESS_LIBRARY_DEFINES})
  target_link_libraries(cb PRIVATE str)
  target_link_libraries(cbmap PRIVATE str)
  target_link_libraries(dns PRIVATE stralloc byte case fmt io open socket str taia ucs uint16 ${LIBIPHLPAPI})
  target_link_libraries(errmsg PRIVATE str)
  target_link_libraries(elf PRIVATE byte str range mmap uint64 uint32 uint16)
  target_link_libraries(terminal PRIVATE buffer byte str)
  target_link_libraries(fmt PRIVATE byte str uint64 uint32)
  target_link_libraries(gpio PRIVATE mmap)
  target_link_libraries(hmap PRIVATE str)
  target_link_libraries(http PRIVATE fmt dns errmsg byte io scan socket stralloc str ${TLS_LIBRARIES})
  # io_block.c/io_nonblock.c call ndelay_off/ndelay_on (already an
  # equivalent fcntl/ioctlsocket sequence) instead of duplicating it. This
  # makes io<->ndelay mutually dependent, same as the pre-existing
  # socket<->ndelay cycle below -- CMake resolves circular STATIC lib deps
  # by repeating them on the link line, so this is a known-working pattern
  # here already.
  target_link_libraries(io PRIVATE buffer iarray array byte fmt open taia ndelay ${LIBMSWSOCK})
  target_link_libraries(iob PRIVATE io array byte str)
  target_link_libraries(iom PRIVATE alloc byte ${LIBPTHREAD})
  target_link_libraries(json PRIVATE hashmap fmt scan)
  target_link_libraries(macho PRIVATE byte str uint32 uint16 uint64)
  target_link_libraries(bmap PRIVATE str)
  target_link_libraries(mmap PRIVATE seek open scan ${LIBPSAPI})
  target_link_libraries(open PRIVATE str uint32)
  target_link_libraries(path PRIVATE unix dirlist arena strlist scan byte str stralloc)
  # PUBLIC: path's *.c call PathFileExistsW/PathIsRelativeW/PathIsDirectoryW
  # directly, so every executable linking path needs shlwapi too, not just
  # path.a itself -- PRIVATE only affects path's own (moot, for a static
  # lib) link step, not consumers' (this was the actual mingw link failure:
  # `program(genmakefile ... path ...)` linked path without also getting
  # shlwapi).
  target_link_libraries(path PUBLIC ${LIBSHLWAPI})
  target_link_libraries(pe PRIVATE uint64 uint32 uint16)
  target_link_libraries(playlist PRIVATE byte fmt scan str xml)
  target_link_libraries(scan PRIVATE byte str)
  target_link_libraries(socket PRIVATE io iarray byte fmt ndelay scan uint16 ${LIBMSWSOCK})
  target_link_libraries(sse PRIVATE stralloc byte scan)
  target_link_libraries(str PRIVATE byte)
  target_link_libraries(stralloc PRIVATE buffer alloc open byte fmt str)
  target_link_libraries(strarray PRIVATE array unix)
  target_link_libraries(strlist PRIVATE stralloc buffer)
  target_link_libraries(taia PRIVATE tai)
  target_link_libraries(textbuf PRIVATE byte playlist)
  target_link_libraries(uint64 PRIVATE uint32)
  target_link_libraries(xml PRIVATE buffer array strlist hmap alloc)
  target_link_libraries(json PRIVATE slist hmap stralloc buffer alloc)
  target_link_libraries(ndelay PRIVATE socket)
  target_link_libraries(process PRIVATE wait errmsg)
  target_link_libraries(ihex PRIVATE scan byte)
  target_link_libraries(uint32 PRIVATE taia tai)
  target_link_libraries(tls PRIVATE unix io iarray buffer byte str ${TLS_LIBRARIES})
  target_link_libraries(http PRIVATE dns errmsg byte io scan tls socket stralloc str)
  target_link_libraries(tokenizer PRIVATE buffer byte str)
  target_link_libraries(cpp PRIVATE errmsg hashmap strarray path case str buffer)
endif(NOT BUILD_SHARED AND NOT BUILD_STATIC)

if(BUILD_SHARED)
  add_library(c-utils SHARED ${ALL_SOURCES})
  if(MSYS)
    set(LIBPREFIX "msys-")
  else(MSYS)
    if(CYGWIN)
      set(LIBPREFIX "cyg")
    else(CYGWIN)
      if(MINGW)
        set(LIBPREFIX "lib")
      else(MINGW)
        if(WIN32)
          set(LIBPREFIX "")
        else(WIN32)

        endif(WIN32)
      endif(MINGW)
    endif(CYGWIN)
  endif(MSYS)
  set_target_properties(c-utils PROPERTIES SOVERSION 1.0 PREFIX "${LIBPREFIX}")

  # When BUILD_SHARED/BUILD_STATIC is set, add_program() (cmake/Functions.cmake)
  # overrides every program()'s per-module deps with just this single combined
  # target (OVERRIDE_DEPS), discarding any Windows import libs (${LIBSHLWAPI},
  # ${LIBMSWSOCK}, ...) individual program() calls list -- so any such library
  # a module here needs (e.g. path/*.c calling PathFileExistsW etc.) has to be
  # linked here instead, not at the per-module or per-program target_link_libraries.
  # the defines which the modules get one by one without the combined library
  target_compile_definitions(c-utils PRIVATE ${COMPRESS_LIBRARY_DEFINES})
  set_target_properties(c-utils PROPERTIES COMPILE_FLAGS "${MUX_DEFS}")
  target_link_libraries(c-utils PRIVATE ${TLS_LIBRARIES} ${COMPRESSION_LIBRARIES} ${ZLIB_LIBRARY} ${LIBMSWSOCK} ${LIBSHLWAPI})

  install(TARGETS c-utils DESTINATION lib)
endif(BUILD_SHARED)

if(BUILD_STATIC)

  add_library(c-utils-static STATIC ${ALL_SOURCES})
  if(MSYS)
    set(LIBPREFIX "msys-")
  else(MSYS)
    if(CYGWIN)
      set(LIBPREFIX "cyg")
    else(CYGWIN)
      if(MINGW)
        set(LIBPREFIX "lib")
      else(MINGW)
        if(WIN32)
          set(LIBPREFIX "")
        else(WIN32)

        endif(WIN32)
      endif(MINGW)
    endif(CYGWIN)
  endif(MSYS)

  # the defines which the modules get one by one without the combined library
  target_compile_definitions(c-utils-static PRIVATE ${COMPRESS_LIBRARY_DEFINES})
  set_target_properties(c-utils-static PROPERTIES COMPILE_FLAGS "${MUX_DEFS}")
  target_link_libraries(c-utils-static PRIVATE ${TLS_LIBRARIES} ${COMPRESSION_LIBRARIES} ${ZLIB_LIBRARY} ${LIBMSWSOCK} ${LIBSHLWAPI})

  set_target_properties(c-utils-static PROPERTIES OUTPUT_NAME c-utils)

  install(TARGETS c-utils-static DESTINATION lib)
endif(BUILD_STATIC)

#dump_list(ALL_SOURCES)
