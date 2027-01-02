# The game: host runtime + recompiled code from port/runtime and port/gen.
get_filename_component(PORT ${CMAKE_CURRENT_SOURCE_DIR}/../../../.. ABSOLUTE)
file(GLOB GEN_SRC ${PORT}/gen/*.c)
file(GLOB RT_SRC CONFIGURE_DEPENDS ${PORT}/runtime/*.c)
file(GLOB RT_CXX CONFIGURE_DEPENDS ${PORT}/runtime/*.cpp)

add_library(lbgen OBJECT ${GEN_SRC})
set_property(TARGET lbgen PROPERTY JOB_POOL_COMPILE gen)
target_include_directories(lbgen PRIVATE ${PORT}/runtime ${PORT}/gen)
target_compile_definitions(lbgen PRIVATE GAME_OBLIVION)
# -DLB_STRICT_ORDER=ON: full x86 memory ordering in the recompiled code (as 0.17-0.20; slower)
option(LB_STRICT_ORDER "x86 (TSO) ordering for guest memory accesses" OFF)
if(LB_STRICT_ORDER)
  target_compile_definitions(lbgen PRIVATE LB_STRICT_ORDER)
endif()
target_compile_options(lbgen PRIVATE -std=gnu11 -O2 -mtune=cortex-a73 -g0 -fno-strict-aliasing -fwrapv -fsigned-char -w -fPIC)
# The lifted D3DCompiler runs every runtime shader compile (on the phone's GPU
# path): build it with full optimisation. Everything is -O2 now (speed).
file(GLOB D3DC_SRC ${PORT}/gen/x3da_*.c)
set_source_files_properties(${D3DC_SRC} PROPERTIES COMPILE_OPTIONS "-O2")

# meshoptimizer (optional): third_party/meshoptimizer/src, see third_party/meshoptimizer/README.md
set(MO_DIR ${PORT}/third_party/meshoptimizer/src)
option(LB_MESHOPT "reorder static index buffers with meshoptimizer" ON)
if(LB_MESHOPT AND EXISTS ${MO_DIR}/meshoptimizer.h)
  file(GLOB MO_SRC ${MO_DIR}/*.cpp)
  add_library(meshoptimizer STATIC ${MO_SRC})
  target_include_directories(meshoptimizer PUBLIC ${MO_DIR})
  target_compile_options(meshoptimizer PRIVATE -O2 -fPIC -w)
  set(HAVE_MESHOPT ON)
else()
  message(STATUS "meshoptimizer not found in ${MO_DIR}: building without it")
endif()

add_library(main SHARED ${RT_SRC} ${RT_CXX} $<TARGET_OBJECTS:lbgen>)
target_include_directories(main PRIVATE ${PORT}/runtime ${PORT}/gen ../sdlinc
    ../dxvk/include/native/directx ../dxvk/include/native/windows ../dxvk/include/native)
target_compile_definitions(main PRIVATE DXVK_NATIVE GAME_OBLIVION)
target_compile_options(main PRIVATE -O2 -fno-strict-aliasing -fwrapv -fsigned-char -Wno-everything
    $<$<COMPILE_LANGUAGE:C>:-std=gnu11>)
if(ANDROID)
  # Calls between lifted functions in libmain stay local. Keep their symbols
  # exported for profiler reports and the linker's --wrap hooks below.
  target_link_options(main PRIVATE "-Wl,-Bsymbolic-functions")
  if(NOT LB_STRICT_ORDER)
    set_source_files_properties(${PORT}/runtime/oblivion_copy.c PROPERTIES COMPILE_DEFINITIONS DUO_SHORT_COPY)
    set_source_files_properties(${PORT}/runtime/oblivion_vertex.c PROPERTIES COMPILE_DEFINITIONS DUO_VERTEX_STREAM)
    target_link_options(main PRIVATE "-Wl,--wrap=f_9812C0" "-Wl,--wrap=f_76E610")
  endif()
  target_link_options(main PRIVATE "-Wl,--wrap=f_6605A0")
  # Apply Duo rendering to the guest's interface passes.
  target_link_options(main PRIVATE "-Wl,--wrap=f_70E0A0" "-Wl,--wrap=f_57F170"
    "-Wl,--wrap=f_403520" "-Wl,--wrap=f_4032D0"
    "-Wl,--wrap=f_4046A0" "-Wl,--wrap=f_403190")
endif()
target_link_libraries(main PRIVATE SDL2 dxvk_d3d9 m $<$<BOOL:${ANDROID}>:log> $<$<BOOL:${ANDROID}>:android>)
if(HAVE_MESHOPT)
  target_compile_definitions(main PRIVATE LB_MESHOPT)
  target_link_libraries(main PRIVATE meshoptimizer)
endif()
