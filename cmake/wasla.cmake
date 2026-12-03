# Release
file(STRINGS wasla_version.txt WASLA_VERSION)
add_compile_definitions(WASLA_VERSION=\"${WASLA_VERSION}\")

# Debug
set(CMAKE_CXX_FLAGS_DEBUG "${CMAKE_CXX_FLAGS_DEBUG} -DWASLA_CPP_DEBUG")

# Func
function(wasla_add_compile_definitions arg)
    message("[add_compile_definitions] ${ARGV}")
    add_compile_definitions(${ARGV})
endfunction()
