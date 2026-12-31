# the bios start code uses what follows the program: a bigger one would replace it, and the console would not start
file(SIZE ${FILE} SIZE)
if (SIZE GREATER ${MAX_SIZE})
    file(REMOVE ${FILE})
    message(FATAL_ERROR "${FILE} is too big for the bios: ${SIZE} bytes, maximum is ${MAX_SIZE}")
endif ()
math(EXPR FREE "${MAX_SIZE} - ${SIZE}")
message(STATUS "program size: ${SIZE} bytes, free: ${FREE} bytes")
