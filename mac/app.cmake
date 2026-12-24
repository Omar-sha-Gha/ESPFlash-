set(resources mac/ESPFlash.icns LICENSE THIRD_PARTY_NOTICES.md)
configure_file(vendor/flasher/LICENSE "${CMAKE_CURRENT_BINARY_DIR}/Apache-2.0.txt" COPYONLY)
list(APPEND resources "${CMAKE_CURRENT_BINARY_DIR}/Apache-2.0.txt")
set_source_files_properties(${resources} PROPERTIES MACOSX_PACKAGE_LOCATION Resources)
add_executable(ESPFlash MACOSX_BUNDLE mac/main.mm src/backend.cpp port/mac_port.mm ${resources})
set_target_properties(ESPFlash PROPERTIES
  MACOSX_BUNDLE_INFO_PLIST "${CMAKE_CURRENT_SOURCE_DIR}/mac/Info.plist"
  OBJCXX_STANDARD 20 OBJCXX_STANDARD_REQUIRED YES)
target_include_directories(ESPFlash PRIVATE src port mac)
target_compile_options(ESPFlash PRIVATE $<$<COMPILE_LANGUAGE:OBJCXX>:-fobjc-arc>)
target_link_options(ESPFlash PRIVATE -Wl,-dead_strip)
target_link_libraries(ESPFlash PRIVATE flasher "-framework AppKit" "-framework Foundation"
  "-framework UniformTypeIdentifiers" "-framework IOKit" "-framework CoreFoundation")
if(NOT CMAKE_GENERATOR STREQUAL "Xcode")
  add_custom_command(TARGET ESPFlash POST_BUILD
    COMMAND /usr/bin/codesign --force --sign - "$<TARGET_BUNDLE_DIR:ESPFlash>" VERBATIM)
endif()
