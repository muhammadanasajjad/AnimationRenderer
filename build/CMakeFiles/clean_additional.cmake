# Additional clean files
cmake_minimum_required(VERSION 3.16)

if("${CONFIG}" STREQUAL "" OR "${CONFIG}" STREQUAL "")
  file(REMOVE_RECURSE
  "AnimationRasteriser_autogen"
  "CMakeFiles/AnimationRasteriser_autogen.dir/AutogenUsed.txt"
  "CMakeFiles/AnimationRasteriser_autogen.dir/ParseCache.txt"
  )
endif()
