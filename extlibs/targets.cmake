##
# @file    targets.cmake
# @version 1.0.0
# @author  Forrest Jablonski
#

##
# @brief Links target to fmt library.
#
function(ym-link-to-fmt Target Visibility)

   if (NOT Visibility MATCHES "(PUBLIC|PRIVATE|INTERFACE)")
      message(FATAL_ERROR "Visibility must match (PUBLIC|PRIVATE|INTERFACE). Got ${Visibility}.")
   endif()

   find_library(YM_FMT_LIB
      NAMES fmt
      PATHS ${YM_ExtLibsDir}/build/fmt
      NO_DEFAULT_PATH)

   if (YM_FMT_LIB)
      target_link_libraries(${Target} ${Visibility} ${YM_FMT_LIB})
      target_include_directories(${Target} ${Visibility} ${YM_ExtLibsDir}/fmt/include)
   else()
      message(FATAL_ERROR "fmt lib not found. Must build external libraries first.")
   endif()

endfunction()
