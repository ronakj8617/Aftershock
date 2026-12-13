# Compiler warning configuration shared by all Aftershock targets.
function(aftershock_set_warnings target)
  if(MSVC)
    target_compile_options(${target} PRIVATE /W4 /permissive-)
    if(AFTERSHOCK_WERROR)
      target_compile_options(${target} PRIVATE /WX)
    endif()
    return()
  endif()

  target_compile_options(${target} PRIVATE
    -Wall
    -Wextra
    -Wpedantic
    -Wshadow
    -Wnon-virtual-dtor
    -Wcast-align
    -Wunused
    -Woverloaded-virtual
    -Wdouble-promotion
    -Wformat=2
  )

  if(AFTERSHOCK_WERROR)
    target_compile_options(${target} PRIVATE -Werror)
  endif()
endfunction()
