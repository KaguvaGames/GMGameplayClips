set(SRC_DIR ${CMAKE_CURRENT_LIST_DIR})

# =============================================================================
# GameMaker iOS integration (optional)
# =============================================================================
set(EXT_GM_XCODEPROJ_OVERRIDE "/ABS/PATH/TO/GAME.xcodeproj" CACHE STRING "" FORCE)
set(EXT_GM_APP_TARGET_OVERRIDE "" CACHE STRING "" FORCE)

set(EXT_PUBLIC_HEADERS_IOS
    "${CMAKE_SOURCE_DIR}/src/ios/${PROJECT_NAME}_ios.h;${CMAKE_SOURCE_DIR}/code_gen/ios/${PROJECT_NAME}Internal_ios.h"
    CACHE STRING "Semicolon-separated list of public headers to embed in the iOS xcframework")
set(EXT_PUBLIC_HEADERS_TVOS "" CACHE STRING "not built")

# =============================================================================
# Sources
#  - src/native: the GML functions
#  - src/core: the recorder, the sound's time line, the MP4 file. No platform code
#  - src/win, src/apple, src/android, src/linux: the system's encoders, graphics and sound
#  - src/gl: OpenGL for Android and Linux
# =============================================================================
file(GLOB TARGET_SRCS CONFIGURE_DEPENDS "${SRC_DIR}/native/*.cpp" "${SRC_DIR}/core/*.cpp")

if(ANDROID)
  file(GLOB _more CONFIGURE_DEPENDS "${SRC_DIR}/android/*.cpp" "${SRC_DIR}/gl/*.cpp")
  # Devices with 16 KB memory pages (required by Google Play): NDK r28 aligns by default, r27 needs this
  target_link_options(${PROJECT_NAME} PRIVATE "-Wl,-z,max-page-size=16384")
  target_link_libraries(${PROJECT_NAME} PRIVATE android log mediandk dl)
elseif(APPLE)
  file(GLOB _more CONFIGURE_DEPENDS "${SRC_DIR}/apple/*.mm")
  target_link_libraries(${PROJECT_NAME} PRIVATE "-framework Foundation" "-framework VideoToolbox" "-framework CoreMedia" "-framework CoreVideo" "-framework AudioToolbox")
  if(CMAKE_OSX_SYSROOT MATCHES "iphone")
    file(GLOB _ios CONFIGURE_DEPENDS "${SRC_DIR}/ios/*.mm")
    list(APPEND _more ${_ios})
    target_link_libraries(${PROJECT_NAME} PRIVATE "-framework UIKit" "-framework OpenGLES" "-framework AVFoundation")
  else()
    target_link_libraries(${PROJECT_NAME} PRIVATE "-framework AppKit" "-framework OpenGL" "-framework IOSurface" "-framework CoreAudio" "-framework AudioUnit")
  endif()
elseif(WIN32)
  file(GLOB _more CONFIGURE_DEPENDS "${SRC_DIR}/win/*.cpp")
  target_link_libraries(${PROJECT_NAME} PRIVATE d3d11 ole32 oleaut32 shell32 mfuuid wmcodecdspuuid strmiids)
elseif(UNIX)
  file(GLOB _more CONFIGURE_DEPENDS "${SRC_DIR}/linux/*.cpp" "${SRC_DIR}/gl/*.cpp")
  target_link_libraries(${PROJECT_NAME} PRIVATE dl pthread)
endif()
list(APPEND TARGET_SRCS ${_more})

if(MSVC)
  file(TO_NATIVE_PATH "${CMAKE_SOURCE_DIR}" _native_dir)
  target_compile_options(${PROJECT_NAME} PRIVATE /utf-8 /bigobj "/d1trimfile:${_native_dir}")
  target_link_options(${PROJECT_NAME} PRIVATE "/PDBALTPATH:%_PDB%")
else()
  target_compile_options(${PROJECT_NAME} PRIVATE "-ffile-prefix-map=${CMAKE_SOURCE_DIR}=GMGameplayClips")
endif()

target_sources(${PROJECT_NAME} PRIVATE ${TARGET_SRCS})
target_include_directories(${PROJECT_NAME} PRIVATE "${SRC_DIR}" "${SRC_DIR}/native")
