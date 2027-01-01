# Official libadrenotools 8fae8ce254dfc1344527e05301e43f37dea2df80
# with its pinned linkernsbypass aa3975893d83ef1bc84c321ec60c65fbf1287887.
# Only the custom Vulkan loader is used. No file redirection or memory hooks.
set(BUILD_SHARED_LIBS OFF)
add_subdirectory(../third_party/adrenotools adrenotools EXCLUDE_FROM_ALL)
add_dependencies(dxvk_d3d9 main_hook hook_impl)
target_sources(dxvk_d3d9 PRIVATE duo_driver.cpp)
target_include_directories(dxvk_d3d9 PRIVATE ${CMAKE_CURRENT_SOURCE_DIR})
target_link_libraries(dxvk_d3d9 PRIVATE adrenotools android dl)
